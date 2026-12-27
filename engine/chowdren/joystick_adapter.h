#ifndef ESA_CHOWDREN_JOYSTICK_ADAPTER_H
#define ESA_CHOWDREN_JOYSTICK_ADAPTER_H
#include "frameobject.h"
#include "legacy_joystick.h"

class LegacyJoystickObject : public FrameObject {
public:
    FRAMEOBJECT_HEAD(LegacyJoystickObject)
    esa::LegacyJoystick controls;
    LegacyJoystickObject(int x, int y, int type_id);
    void update();
    void ignore(int number) { controls.ignore(number); }
    void restore(int number) { controls.restore(number); }
    bool pressed(int number, int button) const { return controls.pressed(number,button); }
    bool pressed_once(int number, int button) const { return controls.pressed_once(number,button); }
    bool any_pressed_once(int number) const { return controls.any_pressed_once(number); }
    bool attached(int number) const { return controls.attached(number); }
    int attached_count() const { return controls.attached_count(); }
    int axis_x(int number) const { return int(controls.axis_x(number)); }
    int axis_y(int number) const { return int(controls.axis_y(number)); }
    int pov_degrees(int number) const { return controls.pov_degrees(number); }
    int last_press(int number) { return controls.last_press(number); }
};
#endif
