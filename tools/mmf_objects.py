#!/usr/bin/env python3
"""Recover MMF2 object definitions, initial instances and animation handles."""
import argparse
import json
import struct
from pathlib import Path
from mmf_extract import chunks, string


def at(data, fmt, offset):
    if offset < 0 or offset+struct.calcsize(fmt)>len(data):
        raise ValueError(f'field {fmt} at {offset} outside {len(data)} bytes')
    return struct.unpack_from(fmt,data,offset)


def animations(data, offset):
    size,count = at(data,'<HH',offset)
    result = {}
    for animation,rel in enumerate(at(data,f'<{count}H',offset+4)):
        if not rel: continue
        base = offset+rel
        directions = {}
        for direction,delta in enumerate(at(data,'<32H',base)):
            if not delta: continue
            pos = base+delta
            minimum,maximum,repeat,back_to,n = at(data,'<BBhhH',pos)
            directions[direction] = {'minimum_speed':minimum,'maximum_speed':maximum,
                'repeat':repeat,'back_to':back_to,'images':at(data,f'<{n}H',pos+8)}
        result[animation] = directions
    return result


def properties(data, object_type):
    if object_type in (0,1):
        size,obstacle,collision,w,h = at(data,'<IHHii',0)
        result={'obstacle':obstacle,'collision':collision,'width':w,'height':h}
        if object_type==1: result['image']=at(data,'<H',16)[0]
        return result
    size,movement,animation,version,counter,system,free,flags = at(data,'<I6HI',0)
    if size != len(data):
        raise ValueError(f'object property size {size} != {len(data)}')
    qualifiers=[]
    for value in at(data,'<8h',20):
        if value == -1: break
        qualifiers.append(value)
    extension,values,strings,new_flags,preferences,identifier,colour,fade_in,fade_out = at(data,'<5H4I',36)
    result={'version':version,'flags':flags,'qualifiers':qualifiers,'new_flags':new_flags,
            'preferences':preferences,'identifier':identifier,'background_colour':colour,
            'offsets':dict(movement=movement,animation=animation,counter=counter,
                           system=system,extension=extension,values=values,strings=strings,
                           fade_in=fade_in,fade_out=fade_out)}
    if values:
        n=at(data,'<H',values)[0]
        result['values']=at(data,f'<{n}i',values+2)
    if strings:
        n=at(data,'<H',strings)[0]
        pos=strings+2; items=[]
        for _ in range(n):
            end=data.index(0,pos); items.append(string(data[pos:end])); pos=end+1
        result['strings']=items
    if animation: result['animations']=animations(data,animation)
    if extension:
        size,maximum,version,identifier,private=at(data,'<5I',extension)
        if size<20 or extension+size>len(data): raise ValueError('invalid extension data')
        result['extension']={'version':version,'identifier':identifier,'private':private,
                             'data_hex':data[extension+20:extension+size].hex()}
    return result


def definitions(data):
    count=at(data,'<I',0)[0]
    pos=4; objects=[]
    for _ in range(count):
        obj={}; blob=None
        for chunk in chunks(data,pos,exact=False):
            kind,payload=chunk['id'],chunk['data']
            if kind==0x4444:
                handle,typ,flags,reserved,ink,parameter=at(payload,'<hhHHII',0)
                obj.update(handle=handle,type=typ,flags=flags,ink_effect=ink,ink_parameter=parameter)
            elif kind==0x4445: obj['name']=string(payload)
            elif kind==0x4446: blob=payload
            pos=chunk['offset']+8+chunk['size']
        if blob is None: raise ValueError('object has no properties')
        obj['properties']=properties(blob,obj['type'])
        objects.append(obj)
    if pos!=len(data): raise ValueError('unparsed object definitions')
    if len({o['handle'] for o in objects})!=len(objects): raise ValueError('duplicate object handles')
    return objects


def instances(data):
    count=at(data,'<I',0)[0]
    if len(data)!=8+20*count: raise ValueError('invalid instance chunk size')
    result=[]
    for i in range(count):
        handle,info,x,y,parent_type,parent,layer,pad=at(data,'<HHii4h',4+i*20)
        result.append(dict(handle=handle,object_info=info,x=x,y=y,parent_type=parent_type,
                           parent_handle=parent,layer=layer))
    return result


def layers(data):
    count=at(data,'<I',0)[0];pos=4;result=[]
    for _ in range(count):
        flags,x,y,backgrounds,background_index=at(data,'<Iffii',pos);pos+=20
        end=data.index(0,pos);name=string(data[pos:end]);pos=end+1
        result.append(dict(name=name,flags=flags,x_coefficient=x,y_coefficient=y,
                           background_count=backgrounds,background_index=background_index))
    if pos!=len(data): raise ValueError('unparsed layers bytes')
    return result


def extract(folder):
    path=next(folder.glob('chunk-*-2229.bin'))
    objects=definitions(path.read_bytes())
    by_handle={o['handle']:o for o in objects}
    (folder/'objects.json').write_text(json.dumps(objects,ensure_ascii=False,indent=2)+'\n')
    for frame in sorted(folder.glob('frame-*')):
        found=instances((frame/'3338.bin').read_bytes())
        for instance in found:
            obj=by_handle[instance['object_info']]
            instance['name']=obj.get('name','')
        (frame/'instances.json').write_text(json.dumps(found,ensure_ascii=False,indent=2)+'\n')
        (frame/'layers.json').write_text(json.dumps(layers((frame/'3341.bin').read_bytes()),ensure_ascii=False,indent=2)+'\n')
        print(frame.name,'instances',len(found))
    print('object definitions',len(objects))
    return objects


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folder',type=Path,nargs='?',default=Path('local/mmf257'))
    extract(parser.parse_args().folder)
