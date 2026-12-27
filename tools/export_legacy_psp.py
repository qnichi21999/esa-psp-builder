"""Read the Steam files locally. The EXE is never run."""
import os
from pathlib import Path
import subprocess
import sys
import mmf_extract
import mmf_objects

root = Path(__file__).resolve().parents[1]
depot, target = map(lambda arg: Path(arg).resolve(), sys.argv[1:])
exe = depot / 'Environmental Station Alpha.exe'
metadata = target.parent / 'mmf257'
mmf_extract.extract(exe, metadata)
mmf_objects.extract(metadata)
target.mkdir()
with (root/'build/export.log').open('w') as log:
    subprocess.run([os.environ['PYPY2'], '-m', 'chowdren.run', exe, target],
                   cwd=root/'vendor/anaconda/Chowdren',
                   env=dict(os.environ, PYTHONPATH='..', PYTHONDONTWRITEBYTECODE='1'),
                   stdout=log, stderr=subprocess.STDOUT, check=True)
for name in ['config.py','Assets.dat','events.h','frame7_1.cpp']:
    if not (target/name).is_file():
        raise RuntimeError('Missing export file '+name)
