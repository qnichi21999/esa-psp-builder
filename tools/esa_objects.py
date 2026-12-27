"""Translate the embedded XLua loadobject table without executing Lua."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def room_switch(src):
    objs=json.loads((src.parent/'mmf257/objects.json').read_text())
    ext=next(o for o in objs if o['handle']==926)['properties']['extension']
    table=bytes.fromhex(ext['data_hex']).split(b'loads =\r\n{',1)[1].split(b'\r\n}',1)[0].decode('ascii')
    factories={int(num):fn for fn,num in re.findall(r'FrameObject \* (create_\w+_(\d+))\(', (src/'objects.h').read_text('latin1'))}
    # XLua resolves object names within the gameplay frame.
    instances=json.loads((src.parent/'mmf257/frame-02/instances.json').read_text())
    handles={i['object_info'] for i in instances}
    names={}
    for o in objs:
        h=o['handle']
        if o['type']==2 and h in handles and h in factories:
            if o['name'] in names: raise ValueError('Ambiguous gameplay object '+o['name'])
            names[o['name']]=factories[h]
    cases=[]
    for line in table.splitlines():
        line=line.strip().replace('math.random(0,7)','random7')
        if not line or line.startswith('--'):continue
        row=re.fullmatch(r'\[(\d+)\] = \{"([^"]+)"((?:, (?:nil|random7|-?\d+)){0,3})(?:, (?:s = "([^"]+)"|multiple = \{(.*)\}))?\},',line)
        if not row:raise ValueError(line)
        number,name,args,flags,multi=row.groups()
        values=['2','0','0']
        for i,v in enumerate(args.split(', ')[1:]):
            if v!='nil':values[i]='(std::rand()%8)' if v=='random7' else str(int(v))
        layer,x,y=values
        assert 0<=int(layer)<5
        cases.append('case '+number+': {')
        for n in re.findall('"([^"]+)"',multi) if multi else [name]:
            cases.append('{ FrameObject *spawned=add_object(%s(loop_loadx_index*8+%s,loop_loady_index*8+%s),%s);'%(names[n],x,y,layer))
            for flag in flags.split('-') if flags else []:
                if flag.startswith('dir,'):call='set_direction(%d)'%int(flag[4:])
                else:call={'invisible':'set_visible(false)','back':'move_back()','front':'move_front()','flash':'flash(0.01f)'}[flag]
                cases.append('spawned->'+call+';')
            cases.append('}')
        cases.append('break;}')
    print('Room IDs:',cases.count('break;}'))
    return '\n'.join(cases)
