#pragma once
#include "legacy_joystick.h"
namespace esa {
// The host owns the options page, labels, focus and confirm/cancel controls.
// Keys 3..8 correspond to virtual joystick buttons 1..6.
class PspOptions {
public:
    enum Key { Scale, Input, Deadzone, Bind1, Bind2, Bind3, Bind4, Bind5, Bind6, Count };
    PspOptions();
    static int choices(int k){
        return k<0||k>=Count ? 0 : k<Deadzone ? 3 : k==Deadzone ? 5 : 6;
    }
    int get(int key) const;
    bool set(int key,int value);
    const char *label(int key) const;
    bool save() const;
    bool load();
    JoystickSample sample(unsigned buttons,unsigned char lx,unsigned char ly) const;
    // Opaque RGBA, source tightly packed, destination 512 x 272.
    bool present(const std::uint32_t *source,int w,int h,std::uint32_t *dest) const;
private:
    unsigned char data[Count];
};
}
