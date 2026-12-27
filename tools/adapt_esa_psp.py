"""Specialize the verified legacy export in a new directory."""
from pathlib import Path
import re, shutil, argparse
ROOT=Path(__file__).resolve().parents[1]

def adapt(src,out):
    config=(src/'config.py').read_text('latin1')
    if 'Environmental Station Alpha' not in config or 'on_frame_7_init' not in (src/'events_61.cpp').read_text('latin1'):
        raise ValueError('Expected ESA legacy export')
    shutil.copytree(src,out)
    header=out/'chowconfig.h'
    cfg=header.read_text()
    assert '#define MAX_OBJECT_ID 928' in cfg
    header.write_text(cfg.replace('#define MAX_OBJECT_ID 928','#define MAX_OBJECT_ID 929\n#define ESA_PSP_KEYS 1'))
    shutil.copyfile(ROOT/'engine/esa/options.cpp',out/'frame7_1.cpp')
    for p in out.glob('events_*.cpp'):
        s=p.read_text('latin1')
        if p.name=='events_61.cpp':
            start=s.index('void Frames::on_frame_7_init()')
            end=s.index('\n}',start)
            init=re.sub(r'^    add_object\((?!create_ini_21).*\n','',s[start:end],flags=re.M)
            assert init.count('add_object(')==1 and init.count('add_background_object(')==2
            s=s[:start]+init+s[end:]
        # ESA continues reading the adapter after disabling gamepad mode.
        # Keep it alive until scene cleanup, ignoring both physical devices.
        s=s.replace('((LegacyJoystickObject*)*it)->destroy();',
                    '((LegacyJoystickObject*)*it)->ignore(1); ((LegacyJoystickObject*)*it)->ignore(2);')
        s=s.replace('keyboard_3(', 'translate_string_to_key(')
        s=s.replace('ultimatefullscreen_0()', 'true').replace('MouseVisible()', 'false')
        s=s.replace('ApplicationFilename()', 'std::string("ESA_PSP")')
        s=s.replace('OpenDebugger();','/* Desktop debugger unavailable on PSP. */')
        s=s.replace('str_controls_50, str_use_66, str_up_56','str_controls_50, str_use_66, std::string("E")')
        s=re.sub(r'\(\(AdvancedDirection\*\)get_instance\(advanceddirectionobject_103_instances\)\)->advdir_5\(', 'esa_turn(',s)
        if 'esa_turn(' in s:
            s='#include <cmath>\nstatic double esa_turn(double a,double b,double speed){double d=std::remainder(b-a,360.0);return std::fmod(a+(d>speed?speed:d< -speed?-speed:d)+360.0,360.0);}\n'+s
        s=re.sub(r'\(\(LayerObject\*\)get_instance\(layerobject_375_instances\)\)->layer_4([01])\(([12]), (.*)\);',lambda m:'layers[%d].coeff_%s = %s;'%(int(m[2])-1,'xy'[int(m[1])],m[3]),s)
        if p.name=='events_2.cpp':
            # Counter qualifier, conditions 79 and 103. Comparison codes 0 and 5.
            assert s.count('->CompareDeceleration(0)')==2
            for op in ('==','>'):
                s=s.replace('->CompareDeceleration(0)','->value '+op+' 0',1)
        if 'ShootToward(' in s:
            factories=dict(re.findall(r'FrameObject \* (create_\w+_(\d+))\(', (src/'objects.h').read_text('latin1')))
            create={num:name for name,num in factories.items()}
            def aim(m):
                import ast
                shot,target=ast.literal_eval(m[2])
                assert target['parent']==(100,2) and shot['use_action_point'] and not any((target['x'],target['y'],shot['x'],shot['y']))
                return ("""{ FrameObject *origin=%s;
            FrameObject *goal=get_instance(bwaaa3_100_instances);
            if(goal)origin->shoot(add_object(%s(0,0),origin->layer),%d,
                get_direction_int(origin->get_action_x(),origin->get_action_y(),goal->x,goal->y));
        }"""%(m[1],create[str(shot['shoot_object'][0])],shot['shoot_speed']))
            s=re.sub(r'(\(\(Active\*\).*?)->ShootToward\((.*)\);',aim,s)
            assert 'ShootToward(' not in s
        if p.name=='events_4.cpp':
            from esa_objects import room_switch
            cases=room_switch(src)
            s='#include <cstdlib>\n'+re.sub(r'xlua_2\((.*)\);\s*xlua_5\(str_loadobject_169\);',lambda m:'switch(int('+m[1]+')){\n'+cases+'\n}',s)
        if p.name=='events_58.cpp':
            # Stock Data/output.lua defines an empty getdata(). The packager
            # rejects modified scripts instead of executing third-party Lua.
            s=re.sub(r'^ +xlua_\d+\(.*\);$', '        // Stock output.lua hook compiled out.',s,flags=re.M)
        # This build only enables these flags. Surface already uses keyed
        # transparency and src_width/height for each blit.
        s=s.replace('->surface_111(1)','->set_transparent_color(Color(255,0,255),false)')
        s=s.replace('->surface_117(1)','->set_src_size(-1,-1)')
        p.write_text(s,'latin1')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('src',type=Path)
    parser.add_argument('out',type=Path)
    args=parser.parse_args()
    adapt(args.src,args.out)
