"""Translate the ESA export's keyboard actions and hints at compile time."""
import re

ARRAY=r'\(\(ArrayObject\*\)get_instance\(array2_472_instances\)\)->get_string\('
SL_KEYS=('RIGHT','LEFT','UP','DOWN','c','x','v','z','e','RETURN','s')
PAGES=('events_2.cpp','events_3.cpp','events_47.cpp','events_48.cpp','events_49.cpp',
       'events_54.cpp','events_55.cpp','events_56.cpp','lazy_objects1.cpp','lazy_objects2.cpp','lazy_objects8.cpp')

def controls(path,s):
    if path.name=='events_47.cpp':
        # The PSP map is a bit mask. A rectangular collision with the
        # whole surface would hide every destination, even visited rooms.
        check='if (!check_overlap(active166_296_instances, surface5_158_instances)) goto event_3857_2_end;'
        if s.count(check)!=1:raise ValueError('Missing teleport discovery check')
        s='extern bool esa_station_revealed(int,int);\n'+s.replace(check,'''for (ObjectIterator it(active166_296_instances); !it.end(); ++it) {
            auto &values=(*it)->alterables->values;
            if (esa_station_revealed(values.get(1),values.get(2))) it.deselect();
        }
        if (!active166_296_instances.has_selection()) goto event_3857_2_end;''')
    if path.name=='lazy_objects1.cpp':
        anchor='class Active3_78 : public Active\n{\npublic:\n'
        if s.count(anchor)!=1:raise ValueError('Title input icon missing')
        s='#include "esa/psp_hints.h"\n'+s.replace(anchor,anchor+
            '    void draw() override { esa::handheld_icon(x-4,y+3); }\n')
    if path.name in ('events_54.cpp','events_55.cpp'):
        # No letter on idle ticks. Only an actual wrong letter resets a code.
        def letter(m):
            test="esa::puzzle_letter() "+m[1]+" '"+m[2].upper()+"'"
            if m[1]=='!=':test='esa::puzzle_letter() && '+test
            return '('+test+')'
        s,n=re.subn(r'\(last_key\) (==|!=) \(translate_string_to_key\(str_([a-z])_\d+\)\)',letter,s)
        if n!=(7 if path.name=='events_54.cpp' else 10):raise ValueError('Letter puzzle changed')
        if path.name=='events_55.cpp':
            s,n=re.subn(r'is_key_pressed_once\(translate_string_to_key\(str_([a-z])_\d+\)\)',
                        lambda m:"(esa::puzzle_letter() == '"+m[1].upper()+"')",s)
            if n!=5:raise ValueError('Crown code changed')
        s='#include "esa/letters.h"\n'+s
    if path.name=='events_2.cpp':
        # Event 38 stores the slot's room X+Y in the BallMovement of all
        # five counters. Hide empty slots, not valid zeroes such as 01:00.
        if s.count('((Counter*)*it)->get_movement()->set_deceleration(')!=5:
            raise ValueError('Unexpected save counter bindings')
        for op in ('==','>'):
            check=f'((Counter*)(*it))->value {op} 0'
            if s.count(check)!=1:raise ValueError('Missing save visibility test')
            s=s.replace(check,f'static_cast<BallMovement*>((*it)->get_movement())->deceleration {op} 0')
    if path.name in ('events_2.cpp','events_3.cpp'):
        # The title screen has separate branches for Enter and the Shoot
        # action. Cross is routed to Enter. Never use Jump as a back button.
        # Leave the secondary shoot branch inactive or the same press will
        # also confirm difficulty on the next frame.
        for obj,key in [('jumpkey_74','x'),('shootkey_77','c')]:
            s=s.replace('translate_string_to_key(((Text*)get_instance('+obj+'_instances))->text)','SDLK_'+key)
    if path.name in ('events_48.cpp','events_56.cpp'):
        s=re.sub(r'translate_string_to_key\('+ARRAY+r'(\d+)(?:, 0)?\)\)',
                 lambda m:'SDLK_'+SL_KEYS[int(m[1])],s)
        for i,k in [(9,'RIGHT'),(10,'LEFT')]:
            s=s.replace(f'translate_string_to_key(global_strings->get({i}))','SDLK_'+k)
    if path.name=='events_47.cpp':
        # Back in the map/status panels and in Quit. In the last case this
        # must take the No branch even when Yes happens to be highlighted.
        n=0
        lines=s.splitlines(keepends=True)
        for i,line in enumerate(lines):
            if not re.search(r'goto event_387[567]_2_end;',line):continue
            if ('active497_676_instances' in line and 'values.get(9)' in line) or (
                    'active441_612_instances' in line and 'get_frame()' in line):
                lines[i]=line.replace('if (!(', 'if (!is_key_pressed_once(SDLK_BACKSPACE) && !(',1)
                n+=1
        if n!=4:raise ValueError('Missing pause menu back actions')
        s=''.join(lines)
    if path.name=='events_49.cpp':
        pattern=r'(?:str_button_533\+)?lowercase_string\('+ARRAY+r'(\d+)(?:, [01])?\)\)'
        s,n=re.subn(pattern,r'esa::button_hint(\1)',s)
        if n!=17:raise ValueError(f'Unexpected dialogue substitutions: {n}')
        # A separate object draws the advance prompt. It no longer needs to
        # search the alphabet for the legacy confirmation key.
        s,n=re.subn(r'(\(\(Active\*\)get_instance\(active567_751_instances\)\)->force_frame)\(string_find\(.*?;',r'\1(0);',s)
        if n!=2:raise ValueError('Missing dialogue button sprite')
        s='#include "esa/psp_hints.h"\n'+s
    if path.name in ('lazy_objects2.cpp','lazy_objects8.cpp'):
        if path.name=='lazy_objects2.cpp':
            obj='Active42_151'
            body='''if (get_direction()==1) { Active::draw(); return; }
        esa::interaction_hint(x,y,blend_color.a);'''
        else:
            obj='Active567_751'
            body='esa::button_icon(x-1,y,0,Color(255,223,142,blend_color.a));'
        anchor='class '+obj+' : public Active\n{\npublic:\n'
        if s.count(anchor)!=1:raise ValueError(f'Missing prompt {obj}')
        method='    void draw() override {\n        '+body+'\n    }\n'
        s='#include "esa/psp_hints.h"\n'+s.replace(anchor,anchor+method)
    return s
