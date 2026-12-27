#include "joystick_adapter.h"
#ifdef __PSP__
#include <pspctrl.h>
#include "psp_session.h"
#else
#include "platform.h"
#include "input.h"
#endif

LegacyJoystickObject::LegacyJoystickObject(int x,int y,int type_id)
    : FrameObject(x,y,type_id) {}

void LegacyJoystickObject::update() {
#ifdef ESA_PSP_KEYS
    // pad.cpp has already sampled the PSP and applied the user's bindings.
    // Don't report a second, independent WinMM device to the legacy events.
    return;
#elif defined(__PSP__)
    SceCtrlData pad={};
    if(sceCtrlPeekBufferPositive(&pad,1)>0){
        controls.update(1,esa::psp_session().read(pad.Buttons,pad.Lx,pad.Ly));
    }else{
        esa::JoystickSample neutral;
        neutral.attached=true;
        neutral.x=neutral.y=32767;
        controls.update(1,neutral);
    }
#else
    for (int device=1; device<=2; ++device) {
        esa::JoystickSample sample;
        sample.attached=is_joystick_attached(device);
        if (sample.attached) {
            for (int button=1; button<=32; ++button) {
                if (is_joystick_pressed(device,button))
                    sample.buttons |= std::uint32_t(1) << (button-1);
            }
            sample.x=esa::winmm_axis(get_joystick_axis_raw(device,CHOWDREN_AXIS_LEFTX));
            sample.y=esa::winmm_axis(get_joystick_axis_raw(device,CHOWDREN_AXIS_LEFTY));
            sample.pov=esa::winmm_pov(get_joystick_dpad_degrees(device));
        }
        controls.update(device,sample);
    }
#endif
}
