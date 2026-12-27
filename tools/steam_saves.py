"""Read Steam saves and create PSP files in memory. Never write to either source."""
import configparser
import io
from pathlib import Path
import re
import tempfile

SLOTS = ('save1', 'save2', 'save3')
KEYS = {k.lower(): k for k in ('paikkaX','paikkaY','pelaajaX','pelaajaY','HPmax')}

def read_folder(folder):
    folder = Path(folder).expanduser().resolve()
    if (folder/'MMFApplications').is_dir():
        folder = folder/'MMFApplications'
    paths = {}
    for item in folder.iterdir():
        name = item.name.lower()
        if not re.fullmatch(r'esa_save\.lar|l?map[123]\.arr(?:\.mask)?',name):
            continue
        if name in paths or item.is_symlink() or not item.is_file() or item.stat().st_size > 1048576:
            raise ValueError('Ambiguous or invalid save file: '+item.name)
        paths[name] = item
    if 'esa_save.lar' not in paths:
        raise ValueError('Select the MMFApplications folder containing ESA_save.lar')
    parser = configparser.ConfigParser(interpolation=None, delimiters=('=',), strict=True)
    try:
        parser.read_string(paths['esa_save.lar'].read_text(encoding='utf-8-sig'))
    except configparser.Error as exc:
        raise ValueError('Malformed ESA_save.lar') from exc
    groups = {}
    if parser.defaults():
        raise ValueError('Unsupported save defaults')
    for section in parser.sections():
        name = section.lower()
        if name in groups or name not in SLOTS+('global',):
            raise ValueError('Unsupported or duplicate save section: '+section)
        fields = dict(parser[section])
        if not fields:
            continue
        if name in SLOTS:
            for key in ('paikkax','paikkay','pelaajax','pelaajay','hpmax','aika','lisa','tavarat'):
                if not re.fullmatch('[0-9]+',fields.get(key,'')):
                    raise ValueError('Incomplete save section: '+name+' / '+key)
            if int(fields['paikkax']) >= 32 or int(fields['paikkay']) >= 25:
                raise ValueError('Invalid room in '+name)
        groups[name] = fields
    return groups, paths

def convert_map(path, large):
    from PIL import Image
    expected = (257,201) if large else (129,101)
    with Image.open(path,formats=['PNG']) as image:
        if image.size != expected:
            raise ValueError('Wrong dimensions for '+path.name)
        pixels = image.convert('RGBA').getdata()
        bits = bytearray(201*33)
        for i,(r,g,b,a) in enumerate(pixels):
            if a == 0 or (r,g,b) == (0,0,0):
                y,x = divmod(i,expected[0])
                bits[y*33+x//8] |= 1 << (x%8)
    return bytes(bits)

def prepare_saves(steam, existing=None, slot=None):
    imported, paths = read_folder(steam)
    groups, old = read_folder(existing) if existing else ({},{})
    selected = [s for s in SLOTS if s in imported and (slot is None or s == 'save'+str(slot))]
    if not selected:
        raise ValueError('No matching Steam slot found.')
    free = [s for s in SLOTS if s not in groups]
    if len(free) < len(selected):
        raise ValueError('Too few free PSP slots. Select one Steam slot with --slot or keep separate saves.')
    files = {}
    for name in SLOTS:
        if name not in groups:
            continue
        for prefix in ('Map','LMap'):
            key = prefix+name[-1]+'.arr.mask'
            path = old.get(key.lower())
            if not path or path.stat().st_size != 6633:
                raise ValueError('Missing or damaged existing PSP map: '+key)
            files[key] = path.read_bytes()
    for source in selected:
        target = source if source in free else free[0]
        free.remove(target)
        groups[target] = imported[source]
        for prefix in ('Map','LMap'):
            key = prefix+source[-1]+'.arr'
            if key.lower() not in paths:
                raise ValueError('Missing Steam map: '+key)
            files[prefix+target[-1]+'.arr.mask'] = convert_map(paths[key.lower()],prefix=='LMap')
        print('Steam slot',source[-1],'-> PSP slot',target[-1])
    if 'global' in imported:
        flags = groups.setdefault('global',{})
        for k,v in imported['global'].items():
            if k not in flags or (v.isdigit() and flags[k].isdigit() and int(v)>int(flags[k])):
                flags[k] = v
    result = configparser.ConfigParser(interpolation=None)
    result.optionxform = str
    for name in (*SLOTS,'global'):
        if name in groups:
            result[name] = {KEYS.get(k,k):v for k,v in groups[name].items()}
    output = io.StringIO()
    result.write(output,space_around_delimiters=False)
    files['ESA_save.lar'] = output.getvalue().encode('ascii')
    return files

def write_saves(files,dest):
    if dest.exists() or dest.is_symlink():
        raise ValueError('Move the previous import aside first: '+str(dest))
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        folder = Path(tmp)/'MMFApplications'
        folder.mkdir()
        for name,data in files.items():
            (folder/name).write_bytes(data)
            if (folder/name).read_bytes() != data:
                raise OSError('Failed to verify '+name)
        folder.rename(dest)
