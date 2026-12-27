"""Incremental compile keys shared by the ESA PSP and native test builds."""
from pathlib import Path
import shlex,subprocess
def compile_cached(compiler,flags,src,obj):
    dep=obj.with_suffix('.d')
    stamp=obj.with_suffix('.cmd')
    cmd=[str(compiler),*map(str,flags),'-MMD','-MF',str(dep),'-c',str(src),'-o',str(obj)]
    key=shlex.join(cmd)
    if dep.exists() and obj.exists() and stamp.exists() and stamp.read_text()==key:
        deps=shlex.split(dep.read_text().replace('\\\n',' ').split(':',1)[1])
        date=obj.stat().st_mtime_ns
        if deps and str(src) in deps and all(Path(f).exists() and Path(f).stat().st_mtime_ns<date for f in deps):
            return obj
    if stamp.exists():stamp.unlink()
    print(obj.stem,src.name,flush=True)
    subprocess.run(cmd,check=True)
    stamp.write_text(key)
    return obj
