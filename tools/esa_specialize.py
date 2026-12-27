"""Conservative ESA event specializations for the supplied Fusion export.

Do not rewrite the recovered project. Keep the original callback definitions,
including their own conditions, so other call sites and nested loops are intact.
"""
import re
from collections import Counter
import esa_controls, esa_rooms, functools

NUMBER=re.compile(r'\((?P<value>global_values->get\(\d+\)|'
                  r'\(\(Active\*\)(?:get_instance\(\w+_instances\)|\(\*it\))\)->alterables->values\.get\(\d+\))\)'
                  r' (?P<op>==|!=) \((?P<literal>-?\d+)\)')
BYTE=re.compile(r'\(esa::byte_at\(([^;\n]*?)\)\) (==|!=) \((str_\w+)\)')
def number(m):
    k=int(m['literal'])
    if k < -2147483647 or k>2147483647:return m[0]
    return ('!' if m['op']=='!=' else '')+f"esa::number_is<{k}>({m['value']})"

def byte(m):
    # Reject nested string expressions and unmatched closing parentheses.
    args=m[1]
    if args.count('(')!=args.count(')') or 'esa::byte_at(' in args:return m[0]
    return ('!' if m[2]=='!=' else '')+f'esa::byte_is({args}, {m[3]})'

def guard(body):
    """Only skip an event if its unmodified body cannot act.

    Recognize positive initial selections, simple loops and pure initial
    comparisons. Keep OR branches, timers, qualifier filters, random calls,
    negative collision tests and all unrecognized event shapes untouched.
    """
    match=re.fullmatch(r'    // event (\d+_2)\n    \{\n(.*?)\n    \}\n    event_\1_end: ;',body,re.S)
    if not match or body.count('// event ')!=1:return None
    event,code=match.groups()
    end='goto event_'+event+'_end;'
    lines=code.splitlines()
    group=''
    if lines:
        test=re.fullmatch(r'        if \(!\((group_\w+(?: && group_\w+)*)\)\) '+end,lines[0])
        if test:group=test[1];lines=lines[1:]
    while lines and lines[0].strip().startswith('// group:'):lines=lines[1:]
    if len(lines)<2:return None
    prefix='        if (!('
    suffix=')) '+end
    if lines[0].startswith(prefix) and lines[0].endswith(suffix):
        m=NUMBER.fullmatch(lines[0][len(prefix):-len(suffix)])
        if m and m['op']=='==':
            obj=re.search(r'get_instance\((\w+_instances)\)',m['value'])
            if obj:
                # The outer guard can run before a group's own check.
                # Never dereference a missing instance on that path.
                return ('value',f'{obj[1]}.back_obj && {obj[1]}.back_obj->alterables && '+number(m),'')
            return ('global',number(m),'')
    m=re.fullmatch(r'        (\w+_instances)\.clear_selection\(\);',lines[0])
    if not m:return None
    obj=m[1]
    other=re.fullmatch(r'        (\w+_instances)\.clear_selection\(\);',lines[1])
    if other and len(lines)>2 and lines[2]==f'        if (!check_overlap({obj}, {other[1]})) '+end:
        # overlap_impl returns immediately for an empty second list, but the
        # first list's selection must still be reset when its group is active.
        fallback=(f'if ({group}) ' if group else '')+obj+'.clear_selection();'
        return ('overlap',other[1]+'.back_obj',fallback)
    if lines[1]!='        for (ObjectIterator it('+obj+'); !it.end(); ++it) {':return None
    try:i=lines.index('        }',2)
    except ValueError:return None
    if i+1==len(lines) or lines[i+1]=='        if (!'+obj+'.has_selection()) '+end:
        return ('object',obj+'.back_obj','')
    return None

@functools.lru_cache(maxsize=1)
def callbacks(folder):
    bodies={}
    for path in folder.glob('events_*.cpp'):
        bodies.update(re.findall(r'void Frames::event_func_(\d+)\(\)\n\{\n(.*?)\n\}',path.read_text('latin1'),re.S))
    return bodies

def dispatch(folder,s):
    begin=s.index('void Frames::handle_frame_3_events()')
    end=s.index('\n}',begin)
    guards={n:guard(b) for n,b in callbacks(folder).items()}
    lines=s[begin:end].splitlines()
    out=[]
    total=0
    stats=Counter()
    def condition(line):
        nonlocal total
        call=re.fullmatch(r'    event_func_(\d+)\(\);',line)
        total+=bool(call)
        return guards[call[1]] if call else None
    keys=list(map(condition,lines))
    i=0
    while i<len(lines):
        key=keys[i]
        j=i+1
        while j<len(lines) and keys[j]==key:j+=1
        # Guard consecutive runs with one test. Each original callback still
        # checks its conditions: an earlier action may change later conditions.
        if key and (key[0] not in ('global','value') or j-i>1):
            stats[key[0]]+=j-i
            out.append('    if ('+key[1]+') {')
            out.extend('    '+line for line in lines[i:j])
            out.append('    }'+(' else { '+key[2]+' }' if key[2] else ''))
        else:out.extend(lines[i:j])
        i=j
    print('Guarded',sum(stats.values()),'of',total,'gameplay event calls',dict(stats),flush=True)
    if stats['object']<2800:raise ValueError('Unexpected event layout')
    return s[:begin]+'\n'.join(out)+s[end:]

def dialogue_pages(s):
    """Give the dialogue box a reachable end even if a page is missing."""
    data = '((Active*)get_instance(active67_30_instances))->alterables'
    lookup = (f'{data}->strings.set(0, lowercase_string(((INI*)get_instance('
              f'ini4_185_instances))->get_string({data}->strings.get(1), '
              f'number_to_string({data}->values.get(2)))));')
    if s.count(lookup) != 1:
        raise ValueError('Dialogue page read changed')
    # A missing marker makes the glyph events keep creating objects past
    # the end of the string. Preserve the two valid Fusion page endings.
    return '#include "esa/dialogue.h"\n' + s.replace(
        lookup, lookup.replace('lowercase_string(', 'esa::dialogue_page('))

def specialize(path,out):
    if path.name not in esa_controls.PAGES and not re.fullmatch(r'events_\d+\.cpp',path.name):return path
    s=path.read_text('latin1')
    if path.name=='events_41.cpp':
        # The hidden blocks only test distance against 0 and 9 in the two
        # following events. Avoid software double sqrt for every block.
        start=s.index('    // event 3308_2')
        end=s.index('    event_3310_2_end:',start)
        block=s[start:end]
        line,=[l for l in block.splitlines() if 'values.set(0, sqrt(' in l]
        block=block.replace(line, """            Active *hero=(Active*)get_instance(bwaaa3_100_instances);
            int dx=hero->get_x()-(*it)->get_x(), dy=hero->get_y()-(*it)->get_y();
            int d2=(dx<=-9 || dx>=9 || dy<=-9 || dy>=9)?81:dx*dx+dy*dy;
            (*it)->alterables->values.set(0,d2);""")
        if block.count('values.get(0)) < (9)')!=1 or block.count('values.get(0)) >= (9)')!=1:
            raise ValueError('Unexpected hidden block distance tests')
        s=s[:start]+block.replace(' < (9)', ' < (81)').replace(' >= (9)', ' >= (81)')+s[end:]
    if path.name=='events_42.cpp':
        s='#include "chowconfig.h"\n#include "esa_perf.h"\n'+s
        # Commit completed station data before acknowledging the save.
        start=s.index('    // event 3413_2')
        end=s.index('    event_3413_2_end:',start)
        anchor='        ((Counter*)get_instance(counter7_247_instances))->set(global_values->get(6));'
        block=s[start:end]
        if block.count(anchor)!=1 or block.index('str_aika_139')>block.index(anchor):
            raise ValueError('Unknown station save sequence')
        first=block.index('        ((INI*)get_instance(ini2_48_instances))->set_value_int')
        block=block[:first]+'''#ifdef __PSP__
        const unsigned stationStart=sceKernelGetSystemTimeLow();
#endif
'''+block[first:]
        block=block.replace(anchor, '''        {
            INI *checkpoint=(INI*)get_instance(ini2_48_instances);
            checkpoint->save_file(false);
#ifdef __PSP__
            esa_perf::station(sceKernelGetSystemTimeLow()-stationStart,!checkpoint->changed);
#endif
            if (checkpoint->changed) goto event_3413_2_end;
        }
'''+anchor)
        s=s[:start]+block+s[end:]
    if path.name=='events_52.cpp':
        # The shared upgrade burst runs for 65 ticks. Its rays shrink to
        # zero on tick 50. Never feed that singular scale to SpriteCollision.
        start=s.index('    // event 4784_2')
        end=s.index('    event_4784_2_end:',start)
        block=s[start:end]
        anchor='            ((Active*)*it)->set_x_scale(((Active*)*it)->x_scale+0.12);'
        if block.count(anchor)!=1:raise ValueError('Unexpected upgrade effect')
        block=block.replace(anchor, """            if (((Active*)*it)->y_scale<=0.02001f) {
                ((Active*)*it)->set_visible(false);
                continue;
            }
"""+anchor)
        s=s[:start]+block+s[end:]
    if path.name=='events_8.cpp':s=esa_rooms.room_loader(s,callbacks(path.parent))
    if path.name in ('events_48.cpp','events_49.cpp'):s=dialogue_pages(s)
    if path.name=='events_58.cpp':s=dispatch(path.parent,s)
    s=esa_controls.controls(path,s)
    if path.name.startswith('events_'):
        s=NUMBER.sub(number,s)
        s=BYTE.sub(byte,s)
        s='#include "esa/fast_conditions.h"\n'+s
    dest=out/('esa_'+path.name)
    if not dest.exists() or dest.read_text('latin1')!=s:dest.write_text(s,'latin1')
    return dest
