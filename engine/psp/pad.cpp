#include "chowconfig.h"
#ifdef ESA_PSP_KEYS
#include "manager.h"
#include "keydef.h"
#include "objects.h"
#endif
#include "platform.h"
#include "input.h"
#include "psp_session.h"
#include <pspctrl.h>
namespace {
unsigned current=0;
esa::JoystickSample state;
unsigned bit(int button){return button>0&&button<CHOWDREN_BUTTON_MAX?1u<<button:0;}
float normalized(unsigned x){
    return x>=32767?(x-32767)/32768.f:(int(x)-32767)/32767.f;
}
}
#ifdef ESA_PSP_KEYS
#include "letters.inc"
static void esa_keys(unsigned raw){
    static unsigned old=0,blocked=0,consumed=0;
    static int previous=-1;
    const int keys[]={SDLK_x,SDLK_c,SDLK_e,SDLK_z,SDLK_v,SDLK_s,
                      SDLK_LEFT,SDLK_RIGHT,SDLK_UP,SDLK_DOWN,SDLK_RETURN,SDLK_ESCAPE,SDLK_BACKSPACE};
    unsigned down=state.buttons;
    if(state.attached){
        if(state.x<24576)down|=64;
        if(state.x>40959)down|=128;
        if(state.y<24576)down|=256;
        if(state.y>40959)down|=512;
    }
    int scene=manager.frame?manager.frame->index:-1;
    const bool title=scene==1;
    auto visible=[](unsigned type){
        auto obj=manager.frame->instances.items[type].back_obj;
        return obj && (obj->flags&VISIBLE);
    };
    auto menu_state=[](unsigned type){
        auto obj=manager.frame->instances.items[type].back_obj;
        return obj && obj->alterables?int(obj->alterables->values.get(0)):0;
    };
    const bool paused=scene==2 && menu_state(Active45_155_type)==1;
    const bool talking=scene==2 && visible(Active67_30_type);
    // Use becomes Back on the teleport map. Carry a held Circle across
    // the mode switch without generating a second key press.
    static bool wasPaused=false, circleHeld=false, suppressBack=false;
    const bool circle=(raw&PSP_CTRL_CIRCLE)!=0;
    if(!paused || !circle)suppressBack=false;
    else if(!wasPaused && circleHeld)suppressBack=true;
    wasPaused=paused;
    circleHeld=circle;
    static unsigned release=0;
    release&=raw;
    if(esa::read_letters(raw,scene==2 && !paused && !talking)){
        release=raw;
        consumed|=down;
        down=raw=0;
        state=esa::JoystickSample();
        current=0;
    }else if(release){
        raw&=~release;
        current=raw;
        state=esa::psp_session().read(raw,128,128);
        down=state.buttons;
    }
    consumed&=down;
    if(title || paused || talking){
        // Never allow the currently remapped Shoot/Jump button to double as
        // confirmation. Preserve the map key and the D-pad on the pause page.
        consumed|=down&63;
        down&=title || (raw&(PSP_CTRL_CROSS|PSP_CTRL_CIRCLE))?0x3c0u:0x3e0u;
        if(paused && !suppressBack && (raw&PSP_CTRL_CIRCLE)){
            int sub=menu_state(Active435_606_type);
            down|=(sub==1||sub==2||sub==4)?4096:32;
        }
        if(title && (raw&PSP_CTRL_CIRCLE))down|=2048;
    }else down&=~consumed;
    if((raw&PSP_CTRL_START)||(raw&PSP_CTRL_CROSS))down|=1024;
    if(scene>2 && scene!=6 && (raw&PSP_CTRL_CIRCLE))down|=2048;
    if(raw&PSP_CTRL_LTRIGGER)down|=2048;
    if(scene==6)blocked=down;
    if(previous!=scene && previous>=0)blocked|=down&old;
    previous=scene;
    blocked&=down;
    down&=~blocked;
    for(unsigned i=0;i<13;++i)
        if((down^old)&(1u<<i))manager.on_key(keys[i],(down&(1u<<i))!=0);
    old=down;
}
#endif
void platform_poll_events(){
    SceCtrlData pad={};
    current=0;
    if(sceCtrlPeekBufferPositive(&pad,1)<=0){
        state=esa::JoystickSample();
#ifdef ESA_PSP_KEYS
        esa_keys(0);
#endif
        return;
    }
    state=esa::psp_session().read(pad.Buttons,pad.Lx,pad.Ly);
#ifdef ESA_PSP_KEYS
    esa_keys(pad.Buttons);
#endif
    const int keys[]={CHOWDREN_BUTTON_A,CHOWDREN_BUTTON_X,CHOWDREN_BUTTON_B,
                      CHOWDREN_BUTTON_Y,CHOWDREN_BUTTON_LEFTSHOULDER,CHOWDREN_BUTTON_RIGHTSHOULDER};
    for(int i=0;i<6;++i)if(state.buttons&(1u<<i))current|=bit(keys[i]);
    if(pad.Buttons&PSP_CTRL_START)current|=bit(CHOWDREN_BUTTON_START);
#ifdef ESA_PSP_KEYS
    if(pad.Buttons&PSP_CTRL_LTRIGGER)current|=bit(CHOWDREN_BUTTON_BACK);
#else
    if(pad.Buttons&PSP_CTRL_SELECT)current|=bit(CHOWDREN_BUTTON_BACK);
#endif
    if(state.pov!=65535){
        if(state.x==0)current|=bit(CHOWDREN_BUTTON_DPAD_LEFT);
        if(state.x==65535)current|=bit(CHOWDREN_BUTTON_DPAD_RIGHT);
        if(state.y==0)current|=bit(CHOWDREN_BUTTON_DPAD_UP);
        if(state.y==65535)current|=bit(CHOWDREN_BUTTON_DPAD_DOWN);
    }
}
bool is_joystick_attached(int n){return n==1&&state.attached;}
bool is_joystick_pressed(int n,int button){return n==1&&(current&bit(button));}
bool is_joystick_released(int n,int button){return !is_joystick_pressed(n,button);}
bool any_joystick_pressed(int n){return n==1&&current;}
float get_joystick_axis_raw(int n,int axis){
    if(!is_joystick_attached(n))return 0;
    if(axis==CHOWDREN_AXIS_LEFTX)return normalized(state.x);
    if(axis==CHOWDREN_AXIS_LEFTY)return normalized(state.y);
    return 0;
}
