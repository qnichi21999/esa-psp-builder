"""Plan and verify a local PSP package without loading executable code."""
import hashlib
import json
from pathlib import Path
import unicodedata

PROGRAM=('EBOOT.PBP','Assets.dat')
RESERVED={n.casefold() for n in PROGRAM}|{'controls.psp','controls.tmp','controls.bak','save'}

def check_path(relative):
    parts=relative.split('/')
    for part in parts:
        if (not part or part in ('.','..') or part.endswith((' ','.'))
                or any(c in '<>:"\\|?*' or ord(c)<32 for c in part)):
            raise ValueError('Invalid PSP resource path: '+relative)
    if parts[0].casefold() in RESERVED:
        raise ValueError('Reserved package path: '+relative)

def resources(directory):
    if directory is None:return {}
    if directory.is_symlink() or not directory.is_dir():
        raise ValueError('Expected a local resource directory: '+str(directory))
    result={}
    seen=set()
    def visit(folder):
        for path in sorted(folder.iterdir()):
            if path.name=='.DS_Store' or path.name.startswith('._'):continue
            name=path.relative_to(directory).as_posix()
            check_path(name)
            folded=unicodedata.normalize('NFC',name).casefold()
            if folded in seen:raise ValueError('Case-insensitive path collision: '+name)
            seen.add(folded)
            if path.is_symlink():raise ValueError('Symlink in resource tree: '+name)
            if path.is_dir():visit(path)
            elif path.is_file() and path.stat().st_size<2**31:result[name]=path
            else:raise ValueError('Not a regular file below 2 GiB: '+name)
    visit(directory)
    return result

def digest(path):
    sha=hashlib.sha256()
    size=0
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1<<20),b''):
            sha.update(chunk)
            size+=len(chunk)
    return dict(bytes=size,sha256=sha.hexdigest())

def copy_checked(source,dest):
    dest.parent.mkdir(parents=True,exist_ok=True)
    before=digest(source)
    with source.open('rb') as src,dest.open('xb') as dst:
        for chunk in iter(lambda:src.read(1<<20),b''):dst.write(chunk)
    if digest(dest)!=before:raise ValueError('Resource copy mismatch: '+dest.name)
    return before

def verify_package(folder):
    report=json.loads((folder/'build.json').read_text())
    app=folder/'PSP/GAME/CHOWDREN'
    if not isinstance(report,dict) or not isinstance(report.get('resources',{}),dict):
        raise ValueError('Invalid package report')
    records=dict(report.get('resources',{}))
    for name in records:check_path(name)
    for name in PROGRAM:
        if name not in report:raise ValueError('Missing record: '+name)
        records[name]=report[name]
    for name,expected in records.items():
        path=app/name
        if app.resolve() not in path.resolve().parents or path.is_symlink() or not path.is_file():
            raise ValueError('Missing or external file: '+name)
        if expected!=digest(path):raise ValueError('Checksum mismatch: '+name)
    return len(records)
