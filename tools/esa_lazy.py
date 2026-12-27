"""Delay decoding animation frames until Active::update_frame selects them."""
import re
def lazy_source(src,out):
    if src.name=='image.cpp':
        s=src.read_text()
        a=s.index('Image * get_internal_image(unsigned int i)')
        b=s.index('Image * get_image_cache(',a)
        lazy=s[a:b].replace('get_internal_image(', 'esa_animation_image(').replace('    image->load();','')
        s=s[:a]+lazy+s[a:]
    elif re.fullmatch(r'objects\d+\.cpp',src.name):
        s=src.read_text('latin1')
        s=re.sub(r'(images_\w+\[\d+\] = )get_internal_image\(',r'\1esa_animation_image(',s)
        s='class Image; Image *esa_animation_image(unsigned int);\n'+s
    else:return src
    dest=out/('lazy_'+src.name)
    if not dest.exists() or dest.read_text('latin1')!=s:dest.write_text(s,'latin1')
    return dest
