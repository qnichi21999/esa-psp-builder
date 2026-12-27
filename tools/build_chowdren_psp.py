"""Package an exported, trusted Chowdren C++ project. Never launch its executable."""
import argparse
from psp_options_binding import load_binding
import ast
from psp_resources import resources,copy_checked,verify_package
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
BASE=ROOT/'vendor/anaconda/Chowdren/base'
ENGINE=ROOT/'engine'
SDK=Path(os.environ['PSPDEV']).resolve()

def require(condition,message):
    if not condition:raise ValueError(message)

def local(base,name):
    path=(base/name).resolve()
    require(base in path.parents and path.is_file(),f'Missing or external source: {name}')
    return path

def integer(header,key):
    values=re.findall(r'^\s*#define\s+'+key+r'[ \t]+([0-9]+)[ \t]*$',header,re.M)
    require(len(values)==1,'Expected one integer definition of '+key)
    return int(values[0])

def inspect_assets(folder):
    header=local(folder,'assets.h').read_text()
    counts=[integer(header,k+'_COUNT') for k in ('IMAGE','SOUND','FONT','SHADER','FILE')]
    count=sum(counts)
    require(counts[0]<=65536 and count<=262144,'Too many resources')
    size=2*counts[0]+4*count
    path=local(folder,'Assets.dat')
    total=path.stat().st_size
    require(size<=total<2**31,'Invalid asset archive length')
    with path.open('rb') as f:
        ids=struct.unpack('<%dH'%counts[0],f.read(2*counts[0]))
        offsets=struct.unpack('<%dI'%count,f.read(4*count))
    require(sorted(ids)==list(range(counts[0])),'Invalid preload order')
    require((total==0 if not count else offsets[0]==size and offsets[-1]<total)
            and all(a<b for a,b in zip(offsets,offsets[1:])),'Invalid resource offsets')
    import zlib
    with path.open('rb') as f:
        for i in range(counts[0]):
            f.seek(offsets[i])
            w,h,packed=struct.unpack('<HH8xI',f.read(16))
            end=offsets[i+1] if i+1<count else total
            require(0<w<=2048 and 0<h<=2048 and 0<packed==end-offsets[i]-16,'Invalid sprite record '+str(i))
            decoder=zlib.decompressobj()
            raw=decoder.decompress(f.read(packed),w*h*4+1)
            require(decoder.eof and len(raw)==w*h*4,'Invalid sprite pixels '+str(i))
    return counts

def inspect_project(folder):
    folder=folder.resolve()
    for name in ('events.h','framedata.h','extensions.h','fonts.h','intern.cpp','intern.h','packfiles.cpp'):
        local(folder,name)
    cfg=local(folder,'chowconfig.h').read_text(encoding='latin1')
    w,h,rate,ids=[integer(cfg,k) for k in ('WINDOW_WIDTH','WINDOW_HEIGHT','FRAMERATE','MAX_OBJECT_ID')]
    require(0<w<=2048 and 0<h<=2048 and w*h<=1048576 and 0<rate<=1000 and 0<ids<=65536,'Invalid canvas, frame rate or object count')
    manifest=local(folder,'config.py')
    require(manifest.stat().st_size<=4194304,'Manifest too large')
    data=ast.literal_eval(manifest.read_text(encoding='latin1'))
    require(isinstance(data,dict),'Expected a dictionary in config.py')
    project=[local(folder,n) for n in ('lists.cpp','fonts.cpp')]
    for key in ('frame_srcs','event_srcs','object_srcs','ext_srcs'):
        entries=data.get(key)
        require(isinstance(entries,list) and len(entries)<=8192,'Invalid list '+key)
        if key in ('frame_srcs','event_srcs'):require(entries,'No sources under '+key)
        for name in entries:
            require(isinstance(name,str) and re.fullmatch(r'(?:[a-zA-Z0-9_-]+/)*[a-zA-Z0-9_-]+\.cpp',name),'Invalid source filename')
            if key!='ext_srcs':
                project.append(local(folder,name))
            elif name.startswith('esa/'):
                leaf=name[4:]
                project.append(local(ENGINE,leaf if (ENGINE/leaf).is_file() else 'chowdren/'+leaf))
            else:
                project.append(local(BASE,name))
    runtime=[BASE/(n+'.cpp') for n in 'run common movement broadphase image fpslimit stringcommon pools assetfile media render font keyconv profiler'.split()]
    runtime+=[ENGINE/(n+'.cpp') for n in 'legacy_joystick psp_session psp_options psp/files psp/storage psp/console psp/pad psp/audio psp/module'.split()]
    spec=load_binding(folder)
    if spec:runtime.append(ENGINE/'psp/options_binding.cpp')
    sources=list(dict.fromkeys(runtime+project+[BASE/'shaderparam.cpp']))
    return sources,dict(width=w,height=h,fps=rate,resource_counts=inspect_assets(folder),sources=len(sources),options_rows=len(spec["rows"]) if spec else 0)

def verify(out):
    pbp=(out/'EBOOT.PBP').read_bytes()
    offsets=struct.unpack_from('<8I',pbp,8)
    require(pbp[:4]==b'\0PBP' and list(offsets)==sorted(offsets) and offsets[0]==40 and offsets[-1]==len(pbp),'Invalid PBP offsets')
    prx=out/'application.prx'
    data=prx.read_bytes()
    require(data==pbp[offsets[6]:] and data[:6]==b'\x7fELF\1\1' and struct.unpack_from('<H',data,18)[0]==8,'Invalid MIPS payload')
    sections=subprocess.check_output([SDK/'bin/psp-readelf','-SW',prx],text=True)
    for section in ('.lib.ent ','.lib.stub ','.rodata.sceModuleInfo '):require(section in sections,section)
    symbols=subprocess.check_output([SDK/'bin/psp-nm','-C',out/'application.elf'],text=True)
    for symbol in (' T GameManager::run()', ' T Frame::update()', ' T Frame::draw(int)', ' T platform_poll_events()', ' R __library_exports',' T module_start',' R module_info',' D sce_newlib_heap_kb_size'):
        require(symbol in symbols,'Missing '+symbol)
    require(not any(row.lstrip().startswith('U ') for row in symbols.splitlines()),'Unresolved references')
    return symbols

def link(out,objects,title,env):
        (out/'Makefile').write_text('TARGET = application\nOBJS = '+' '.join(objects)+'''
LIBS = -lpspgu -lpsppower -lvorbisfile -lvorbis -logg -lpspaudiolib -lpspaudio -lstdc++ -lm
LDFLAGS = -Wl,--gc-sections,-u,__library_exports,-u,sce_newlib_heap_kb_size,-u,sce_newlib_stack_kb_size,-u,sce_newlib_attribute
BUILD_PRX = 1
PSP_FW_VERSION = 660
PSP_LARGE_MEMORY = 0
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = '''+title+'''
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
''')
        subprocess.run(['make','-s'],cwd=out,env=env,check=True)
