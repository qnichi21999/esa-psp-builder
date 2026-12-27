"""Compile a compact index for this copy of ESA's seekable PCM sound bank."""
from pathlib import Path
import re, struct
from build_chowdren_psp import inspect_assets

def make_index(folder, out):
    counts=inspect_assets(folder)
    images,sounds=counts[:2]
    names={int(n):name for name,n in re.findall(
        r'#define SOUND_(\w+) (\d+)', (folder/'assets.h').read_text())}
    # These actions recur together in platforming and dialogue. Keep them
    # resident. Uncommon SFX and music share a separate bounded page cache.
    hot=('UI_', 'PLAYER_JUMP', 'PLAYER_GUN', 'PLAYER_FOOTSTEP', 'PLAYER_GETHIT',
         'GENERAL_ROCK_HIT','GENERAL_DROPLET','PLAYER_SWIM')
    records=[]
    used=0
    with (folder/'Assets.dat').open('rb') as f:
        f.seek(images*6)
        offsets=struct.unpack('<%dI'%sounds,f.read(4*sounds))
        for i,offset in enumerate(offsets):
            f.seek(offset)
            typ,length=struct.unpack('<II',f.read(8))
            end=f.tell()+length
            riff,_,wave=struct.unpack('<4sI4s',f.read(12))
            if typ!=1 or riff!=b'RIFF' or wave!=b'WAVE':
                raise ValueError(f'Sound {i} must be converted with esa_pcm.py first')
            fmt=None
            while f.tell()+8<=end:
                tag,size=struct.unpack('<4sI',f.read(8))
                if size>end-f.tell():raise ValueError(f'Bad chunk in sound {i}')
                if tag==b'fmt ':
                    fmt=struct.unpack('<HHIIHH',f.read(16))
                    size-=16
                elif tag==b'data' and fmt:
                    enc,ch,rate,_,align,bits=fmt
                    if enc!=1 or ch not in (1,2) or bits!=16 or align!=ch*2 or size%align or not 1000<=rate<=65535:
                        raise ValueError(f'Unsupported PCM format for sound {i}')
                    pin=names[i].startswith(hot) and size<=65536
                    records.append((f.tell(),size//align,rate,ch,int(pin)))
                    used+=size if pin else 0
                    break
                f.seek(size+(size&1),1)
            else:raise ValueError(f'Missing PCM data for sound {i}')
    if used>1024*1024:raise ValueError('Resident sound budget exceeded')
    body='// Generated from this build of Assets.dat. PCM offsets are in bytes.\n'
    body+='constexpr unsigned residentBytes=%d;\n'%used
    body+='constexpr PcmEntry pcmIndex[]={\n'+''.join('    {%d,%d,%d,%d,%d},\n'%r for r in records)+'};\n'
    path=out/'esa_pcm_index.h'
    if not path.exists() or path.read_text()!=body:path.write_text(body)
    if offsets[0]>1536*1024:raise ValueError('Image archive exceeds PSP cache budget')
    header=out/'esa_image_size.h'
    size='constexpr unsigned esaImageBytes=%d;\n'%offsets[0]
    if not header.exists() or header.read_text()!=size:header.write_text(size)
    print('PCM index:',sounds,'sounds,',sum(x[-1] for x in records),'resident,',used,'bytes',flush=True)
