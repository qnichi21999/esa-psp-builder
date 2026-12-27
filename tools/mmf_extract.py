#!/usr/bin/env python3
"""Read MMF2 build-257 chunks and export event records without executing the EXE.

Layout reference: GPL-3.0 Anaconda mmfparser (Mathias Kaerlev et al.),
data/chunk.pyx and data/chunkloaders/events.pyx. Parameters remain lossless
binary records until their expression and extension semantics are decoded.
"""
import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path


def chunks(data, start=0, exact=True):
    pos = start
    while pos+8 <= len(data):
        kind, flags, size = struct.unpack_from('<HHI', data, pos)
        raw = data[pos+8:pos+8+size]
        if len(raw) != size:
            raise ValueError(f'truncated chunk {kind:x} at {pos:x}')
        if flags == 1:
            expected, compressed = struct.unpack_from('<II', raw)
            if compressed != len(raw)-8:
                raise ValueError('compressed chunk size mismatch')
            payload = zlib.decompress(raw[8:])
            if len(payload) != expected:
                raise ValueError('decompressed chunk size mismatch')
        elif flags == 0:
            payload = raw
        else:
            raise ValueError(f'unsupported chunk flags {flags} at {pos:x}')
        yield {'id':kind, 'flags':flags, 'offset':pos, 'size':size, 'data':payload}
        pos += 8+size
        if kind == 0x7f7f:
            if exact and pos != len(data):
                raise ValueError(f'{len(data)-pos} bytes after last chunk')
            return
    raise ValueError('missing final chunk')


def string(data):
    return data.split(b'\x00',1)[0].decode('cp1252')


def ace(data, pos, condition):
    start = pos
    size, object_type, number, object_info, object_list, flags, other_flags, count, default_type = struct.unpack_from('<HhhHh4B',data,pos)
    pos += 14
    record = {'offset':start, 'size':size, 'object_type':object_type,
              'number':number, 'object_info':object_info, 'object_info_list':object_list,
              'flags':flags, 'other_flags':other_flags, 'default_type':default_type}
    if condition:
        record['identifier'] = struct.unpack_from('<h',data,pos)[0]
        pos += 2
    end = start+size
    if end > len(data) or size < pos-start:
        raise ValueError('invalid condition/action size')
    parameters = []
    for _ in range(count):
        length, kind = struct.unpack_from('<HH',data,pos)
        if length < 4 or pos+length > end:
            raise ValueError('invalid parameter size')
        parameters.append({'type':kind, 'data_hex':data[pos+4:pos+length].hex()})
        pos += length
    if pos != end:
        raise ValueError('unparsed condition/action bytes')
    record['parameters'] = parameters
    return record,end


def events(data):
    pos = 0
    groups = []
    header = {}
    while pos+4 <= len(data):
        tag = data[pos:pos+4]
        pos += 4
        if tag == b'ER>>':
            values = struct.unpack_from('<20h',data,pos)
            pos += 40
            count = struct.unpack_from('<H',data,pos)[0]
            pos += 2
            qualifiers = [struct.unpack_from('<Hh',data,pos+i*4) for i in range(count)]
            pos += count*4
            header = {'max_objects':values[0], 'max_object_info':values[1],
                      'players':values[2], 'condition_counts':values[3:], 'qualifiers':qualifiers}
        elif tag in (b'ERes', b'ERop'):
            value = struct.unpack_from('<I',data,pos)[0]
            pos += 4
            header[tag.decode()] = value
        elif tag == b'ERev':
            total = struct.unpack_from('<I',data,pos)[0]
            pos += 4
            section_end = pos+total
            if section_end > len(data):
                raise ValueError('event section truncated')
            while pos < section_end:
                start = pos
                negative_size, condition_count, action_count, flags, restricted, counter, identifier, undo = struct.unpack_from('<hBBH4h',data,pos)
                end = pos-negative_size
                if negative_size >= 0 or end > section_end:
                    raise ValueError('invalid event group size')
                pos += 14
                group = {'offset':start,'size':-negative_size,'flags':flags,
                         'restricted':restricted,'counter':counter,'identifier':identifier,'undo':undo}
                for name, count, condition in [('conditions',condition_count,True),('actions',action_count,False)]:
                    records = []
                    for _ in range(count):
                        record,pos = ace(data,pos,condition)
                        records.append(record)
                    group[name] = records
                if pos != end:
                    raise ValueError('unparsed event group bytes')
                groups.append(group)
        elif tag == b'<<ER':
            if pos != len(data):
                raise ValueError('unparsed event tail')
            return {'header':header,'groups':groups}
        else:
            raise ValueError(f'unknown event section {tag!r} at {pos-4:x}')
    raise ValueError('missing event terminator')


def extensions(data):
    count, preload = struct.unpack_from('<HH',data)
    pos = 4
    result = []
    for _ in range(count):
        size, handle, magic, version_ls, version_ms = struct.unpack_from('<hHIII',data,pos)
        end = pos+abs(size)
        parts = data[pos+16:end].split(b'\x00')
        result.append({'handle':handle,'magic':magic,'version_ls':version_ls,
                       'version_ms':version_ms,'filename':string(parts[0]),
                       'subtype':string(parts[1]) if len(parts)>1 else ''})
        pos = end
    if pos != len(data):
        raise ValueError('unparsed extension bytes')
    return result


def extract(executable, output):
    data = executable.read_bytes()
    offset = data.find(b'PAME')
    if offset < 0:
        raise ValueError('MMF2 ASCII game header not found')
    runtime, subversion, product, build = struct.unpack_from('<HHII',data,offset+4)
    if product != 2 or build != 257:
        raise ValueError(f'this parser is verified only for product 2 / build 257, got {product}/{build}')
    output.mkdir(parents=True,exist_ok=True)
    summary = {'source':str(executable),'sha256':hashlib.sha256(data).hexdigest(),
               'runtime_version':runtime,'runtime_subversion':subversion,'product':product,
               'build':build,'frames':[],'chunks':[]}
    for chunk in chunks(data,offset+16):
        kind,payload = chunk['id'],chunk['data']
        index = len(summary['chunks'])
        (output/f'chunk-{index:03}-{kind:04x}.bin').write_bytes(payload)
        summary['chunks'].append({k:v for k,v in chunk.items() if k != 'data'})
        if kind == 0x2224: summary['name'] = string(payload)
        if kind == 0x2223:
            summary['window_width'],summary['window_height'] = struct.unpack_from('<HH',payload,12)
        if kind == 0x2234: summary['extensions'] = extensions(payload)
        if kind == 0x3333:
            number = len(summary['frames'])
            folder = output/f'frame-{number:02}'
            folder.mkdir(exist_ok=True)
            frame = {'index':number,'chunks':[]}
            for sub in chunks(payload):
                typ,part = sub['id'],sub['data']
                (folder/f'{typ:04x}.bin').write_bytes(part)
                frame['chunks'].append({k:v for k,v in sub.items() if k != 'data'})
                if typ == 0x3335: frame['name'] = string(part)
                if typ == 0x3334: frame['width'],frame['height'] = struct.unpack_from('<ii',part)
                if typ == 0x333d:
                    decoded = events(part)
                    (folder/'events.json').write_text(json.dumps(decoded,ensure_ascii=False,indent=2)+'\n')
                    frame['event_groups'] = len(decoded['groups'])
                    frame['conditions'] = sum(len(g['conditions']) for g in decoded['groups'])
                    frame['actions'] = sum(len(g['actions']) for g in decoded['groups'])
            summary['frames'].append(frame)
    (output/'summary.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2)+'\n')
    print(summary.get('name'), 'build', build, f'{summary["window_width"]}x{summary["window_height"]}')
    for frame in summary['frames']:
        print({k:v for k,v in frame.items() if k != 'chunks'})
    print('extensions:', ', '.join(e['filename'] for e in summary.get('extensions',[])))
    return summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('executable',type=Path)
    parser.add_argument('--output',type=Path,default=Path('local/mmf257'))
    args = parser.parse_args()
    extract(args.executable,args.output)
