#!/usr/bin/env python3
"""Build a PSP package from an owned legacy Windows Steam depot."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT/'tools'))
from psp_resources import digest, resources, verify_package

COMMIT = '9b00bb4227cc3ddd6f7baefe06120368bd7226e9'
UPSTREAM = 'https://github.com/fnmwolf/Anaconda.git'
EXE = 'db8443a5a533ff140395c86bd057f3afdfc3b55a0736281eed5c51533e3dfb25'
DATA = '70fac4571bd5ca750863fb10327f4f4b680c749e72a79262d4c857b567e2a703'
VENDOR = ROOT/'vendor/anaconda'
PATCH = ROOT/'patches/anaconda.patch'

def check_depot(depot):
    exe = depot/'Environmental Station Alpha.exe'
    if not exe.is_file() or exe.is_symlink():
        raise ValueError('Select the folder containing Environmental Station Alpha.exe')
    if digest(exe)['sha256'] != EXE:
        raise ValueError('Unsupported EXE. Use the legacy Windows Steam depot 350071 (MMF2 build 257).')
    files = {folder+'/'+name: digest(path) for folder in ('Data', 'In-game music')
             for name, path in resources(depot/folder).items()}
    if hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest() != DATA:
        raise ValueError('Game data differs from the clean legacy depot. Check Data and In-game music.')
    print('Verified legacy Steam EXE and %d resources.' % len(files), flush=True)

def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)

def setup():
    for tool in ('git','make','ffmpeg','c++'):
        if not shutil.which(tool):
            raise ValueError('Missing tool: '+tool)
    from PIL import Image
    if not os.getenv('PSPDEV'):
        raise ValueError('Set PSPDEV to the PSP toolchain directory.')
    sdk = Path(os.environ['PSPDEV']).expanduser().resolve()
    for tool in ('psp-g++','psp-config','psp-nm','psp-readelf','pack-pbp'):
        if not (sdk/'bin'/tool).is_file():
            raise ValueError('Missing PSP tool: '+str(sdk/'bin'/tool))
    os.environ['PSPDEV'] = str(sdk)
    pypy = shutil.which(os.environ.get('PYPY2','pypy2'))
    if not pypy:
        raise ValueError('Set PYPY2 to the path of PyPy 2.7.')
    os.environ['PYPY2'] = str(Path(pypy).absolute())
    run(os.environ['PYPY2'], '-c',
        'import sys, Cython, setuptools, PIL.Image; assert sys.version_info[:2]==(2,7) and hasattr(sys,"pypy_version_info")')
    if not VENDOR.exists():
        VENDOR.parent.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=VENDOR.parent) as tmp:
            src = Path(tmp)/'src'
            run('git','init','-q',src)
            run('git','fetch','--depth=1',UPSTREAM,COMMIT,cwd=src)
            run('git','checkout','-q','--detach',COMMIT,cwd=src)
            run('git','apply','--whitespace=nowarn',PATCH,cwd=src)
            src.rename(VENDOR)
    if subprocess.check_output(['git','rev-parse','HEAD'],cwd=VENDOR,text=True).strip()!=COMMIT:
        raise ValueError('Unexpected Anaconda revision. Move vendor/anaconda aside and retry.')
    run('git','apply','--reverse','--check',PATCH,cwd=VENDOR)
    run(sys.executable,'tools/install_chowdren_extensions.py')
    run(os.environ['PYPY2'],ROOT/'tools/build_anaconda.py','build_ext','--inplace',cwd=VENDOR)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('depot', type=Path, nargs='?')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check',action='store_true',help='validate the game without setting up tools')
    mode.add_argument('--setup',action='store_true',help='prepare compiler dependencies only')
    mode.add_argument('--verify',action='store_true',help='check an existing build')
    parser.add_argument('--saves',type=Path,help='Steam MMFApplications folder. Without a depot, convert saves only.')
    parser.add_argument('--merge-from',type=Path,help='Keep existing PSP slots from a save folder copy')
    parser.add_argument('--slot',type=int,choices=(1,2,3),help='Select one Steam slot')
    args = parser.parse_args()
    if args.saves and (args.setup or args.check or args.verify):
        parser.error('Use --saves alone or with a depot.')
    if (args.merge_from or args.slot) and not args.saves:
        parser.error('--merge-from and --slot need --saves')
    if args.saves:
        from steam_saves import prepare_saves, write_saves
        files = prepare_saves(args.saves, args.merge_from, args.slot)
        if not args.depot:
            dest = ROOT/'build/Imported/save/MMFApplications'
            write_saves(files,dest)
            print('Converted saves:',dest)
            return
    if args.setup:
        setup()
        return
    if args.verify:
        print('Verified package files:',verify_package(ROOT/'build/ESA-PSP'))
        return
    if not args.depot:
        parser.error('Supply the path to the legacy Steam depot.')
    depot = args.depot.expanduser().resolve()
    check_depot(depot)
    if args.check:
        return
    if any((ROOT/'build'/name).exists() for name in ('ESA-PSP','ESA-PSP.zip')):
        raise ValueError('Move build/ESA-PSP and build/ESA-PSP.zip aside before rebuilding.')
    setup()
    run(sys.executable,'tools/package_esa.py',depot)
    if args.saves:
        dest = ROOT/'build/ESA-PSP/PSP/GAME/CHOWDREN/save/MMFApplications'
        write_saves(files,dest)
        print('Saves added to the install folder only. ZIP excludes personal saves.')

if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, ImportError, subprocess.CalledProcessError) as error:
        sys.exit('Build error: '+str(error))
