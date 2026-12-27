"""Compile and package a private copy for PSP."""
from build_chowdren_psp import ROOT,verify,inspect_project
from psp_resources import resources,copy_checked,verify_package
from pathlib import Path
import sys,subprocess,tempfile,json,zipfile,hashlib
depot=Path(sys.argv[1]).resolve()
out=ROOT/'build/ESA-PSP'
archive=out.with_name(out.name+'.zip')
if out.exists() or archive.exists():sys.exit('Move existing build/ESA-PSP and build/ESA-PSP.zip first.')
out.parent.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
    temp=Path(tmp)
    def run(name,*argv):subprocess.run([sys.executable,ROOT/'tools'/name,*argv],check=True)
    stage=temp/'cpp'
    run('export_legacy_psp.py',depot,temp/'raw')
    run('adapt_esa_psp.py',temp/'raw',stage)
    from esa_pcm import prepare
    prepare(stage,temp/'pcm.dat')
    (temp/'pcm.dat').replace(stage/'Assets.dat')
    units=temp/'units'
    run('compile_esa_units.py',stage,units,depot/'Data')
    symbols=verify(units)
    assert 'Frame7::handle_events()' in symbols and 'esa::psp_session()' in symbols
    _,report=inspect_project(stage)
    root=temp/'package'
    app=root/'PSP/GAME/CHOWDREN'
    report.update(title='Environmental Station Alpha',executed=False,options_rows=14,resources={})
    for src in [units/'EBOOT.PBP',stage/'Assets.dat']:
        report[src.name]=copy_checked(src,app/src.name)
    for subdir in ['Data','In-game music']:
        for name,src in resources(depot/subdir).items():
            rel=subdir+'/'+name
            report['resources'][rel]=copy_checked(src,app/rel)
    (root/'build.json').write_text(json.dumps(report,indent=2))
    print('Verified files:',verify_package(root))
    with zipfile.ZipFile(temp/'game.zip','x',zipfile.ZIP_DEFLATED,compresslevel=3) as z:
        for p in sorted(app.rglob('*')):
            if p.is_file():z.write(p,p.relative_to(root))
    with zipfile.ZipFile(temp/'game.zip') as z:
        assert len(z.namelist())==verify_package(root) and z.testzip() is None
    root.rename(out)
    (temp/'game.zip').rename(archive)
    print(archive,hashlib.sha256(archive.read_bytes()).hexdigest())
