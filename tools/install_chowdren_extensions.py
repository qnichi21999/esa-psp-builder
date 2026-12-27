#!/usr/bin/env python3
"""Install the maintained ESA extension overlay into the local Chowdren checkout."""
from pathlib import Path
import shutil

root=Path(__file__).resolve().parents[1]
vendor=root/'vendor/anaconda/Chowdren'
extensions=vendor/'chowdren/writers/extensions'
runtime=vendor/'base/esa'
runtime.mkdir(parents=True,exist_ok=True)
for path in sorted((root/'tools/chowdren_extensions').glob('*.py')):
    shutil.copyfile(path,extensions/path.name)
for path in sorted((root/'engine').glob('*')):
    if path.suffix in ('.h','.cpp'):shutil.copyfile(path,runtime/path.name)
for path in sorted((root/'engine/chowdren').glob('*')):
    if path.suffix in ('.h','.cpp'):shutil.copyfile(path,runtime/path.name)
print('Installed ESA extension overlay:',runtime)
