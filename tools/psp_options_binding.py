"""Generate a typed binding for an exported project's existing options rows."""
import json
KEYS=['scale','input','deadzone']+['button'+str(i) for i in range(1,7)]
SLOTS=['frame','page_slot','page','cursor_slot','action_slot','result_slot']
def check(ok,what):
    if not ok:raise ValueError('psp_options.json: '+what)
def index(v):
    check(type(v) is int and 0<=v<=4095,'expected index in 0..4095')
    return v
def load_binding(folder):
    p=folder/'psp_options.json'
    if not p.exists():return None
    check(not p.is_symlink() and p.stat().st_size<=16384,'expected local JSON up to 16 KiB')
    data=json.loads(p.read_text())
    check(isinstance(data,dict) and set(data)==set(SLOTS+['rows']),'unknown or missing field')
    for k in SLOTS:index(data[k])
    check(len({data[k] for k in SLOTS if k.endswith('_slot')})==4,'numeric slots overlap')
    rows=data['rows']
    check(type(rows) is list and 1<=len(rows)<=9,'expected 1..9 rows')
    cursors,strings,keys=set(),set(),set()
    for r in rows:
        check(isinstance(r,dict) and set(r)=={'cursor','key','title_slot','value_slot','title'},'invalid row')
        check(r['key'] in KEYS and r['key'] not in keys,'invalid or duplicate key')
        keys.add(r['key'])
        check(index(r['cursor']) not in cursors,'duplicate cursor')
        cursors.add(r['cursor'])
        for k in ('title_slot','value_slot'):
            check(index(r[k]) not in strings,'string slots overlap')
            strings.add(r[k])
        title=r['title']
        check(isinstance(title,str) and 1<=len(title)<=48 and title.isascii() and title.isprintable(),'use a printable ASCII title')
    return data

def bind_source(base,out,spec):
    src=(base/'common.cpp').read_text()
    events='    data->handle_events();'
    reset='void Frame::reset()\n{'
    check(src.count(events)==1 and src.count(reset)==1,'unsupported Chowdren frame scheduler')
    preamble=binding_header(spec)
    src=src.replace(events,events+'\n    option_events.update(option_spec,esa::psp_session(),index,*global_values,*global_strings);')
    src=src.replace(reset,reset+'\n    option_events.leave(esa::psp_session());')
    result=out/'bound_common.cpp'
    result.write_text(preamble+src)
    return result

def binding_header(spec):
    rows=[]
    for r in spec['rows']:
        rows.append('{%d,%d,%d,%d,%s}'%(r['cursor'],KEYS.index(r['key']),r['title_slot'],r['value_slot'],json.dumps(r['title']).replace('?',r'\?')))
    return '''#include "options_binding.h"
namespace {
const esa::OptionRow option_rows[] = {%s};
const esa::OptionsBinding option_spec = {%s,option_rows,%d};
esa::OptionsEvents option_events;
}
'''%(',\n'.join(rows),','.join(str(spec[k]) for k in SLOTS),len(rows))
