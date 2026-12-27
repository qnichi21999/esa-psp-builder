"""Incremental PSP compilation for the supplied legacy project."""
from build_chowdren_psp import inspect_project,BASE,SDK,ENGINE
from pathlib import Path
import subprocess,sys,concurrent.futures,shlex
folder=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=True)
sources,_=inspect_project(folder)
from esa_bank import make_index
make_index(folder,out)
from esa_room_bank import make_room_bank
make_room_bank(out, Path(sys.argv[3]))
from esa_boot import instrument
sources[0]=instrument(sources[0],out,(folder/"Assets.dat").stat().st_size)
from esa_lazy import lazy_source
from esa_specialize import specialize
sources=[specialize(lazy_source(src,out),out) for src in sources]
flags=['-std=c++11','-DNDEBUG','-include','alloca.h','-G0','-Os','-fno-exceptions','-fno-rtti','-ffunction-sections','-fdata-sections','-w']
for d in (folder,ENGINE,ENGINE/'psp',ENGINE/'chowdren',BASE,SDK/'psp/sdk/include'):flags+=['-I',d]
flags+=['-isystem',BASE/'include','-I',out,'-DESA_PCM_BANK','-DESA_CURRENT_ADAPTERS','-DCHOWDREN_TEXTURE_GC']
from esa_compile import compile_cached
def compile_unit(pair):
    i,src=pair
    # Keep the generated event code compact. Optimize the hot inner loops.
    hot={'common','movement','broadphase','render','audio','tilemap_view','tilemap_view_adapter',
         'arrayext','active','platformext','sound_player','pad','console','lazy_image','media'}
    options=flags+(['-O2'] if src.stem in hot else [])
    return compile_cached(SDK/'bin/psp-g++',options,src,out/('unit%d.o'%i))
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    list(pool.map(compile_unit,enumerate(sources)))
from build_chowdren_psp import link,verify
import os
link(out,['unit%d.o'%i for i in range(len(sources))],'Environmental Station Alpha',dict(os.environ,PSPDEV=str(SDK),PATH=str(SDK/'bin')+os.pathsep+os.environ['PATH']))
verify(out)
print('Verified',len(sources),'units')
