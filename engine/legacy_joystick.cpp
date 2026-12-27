#include "legacy_joystick.h"

namespace esa {

// Signed ordering is observable in conditions 7 and expression 22.
static std::int64_t signed_mask(std::uint32_t value) {
    return value & 0x80000000u ? std::int64_t(value)-0x100000000LL : value;
}

void LegacyJoystick::update(int number, const JoystickSample &sample) {
    Device &d=devices_[device_index(number)];
    // Expression 24 counts devices even while their controls are ignored.
    d.attached=sample.attached;
    if (d.ignored) return;
    d.previous=d.current;
    // A failed WinMM read leaves the last values in JOYINFOEX unchanged.
    if (sample.attached) {
        d.current=sample.buttons;
        d.x=sample.x;
        d.y=sample.y;
        d.pov=sample.pov;
    }
}

bool LegacyJoystick::pressed(int number, int button) const {
    const Device &d=devices_[device_index(number)];
    return !d.ignored && (d.current & button_mask(button));
}

bool LegacyJoystick::pressed_once(int number, int button) const {
    const Device &d=devices_[device_index(number)];
    return !d.ignored && (d.current & ~d.previous & button_mask(button));
}

bool LegacyJoystick::any_pressed_once(int number) const {
    const Device &d=devices_[device_index(number)];
    return !d.ignored && signed_mask(d.previous)<signed_mask(d.current);
}

bool LegacyJoystick::attached(int number) const {
    const Device &d=devices_[device_index(number)];
    return !d.ignored && d.attached;
}

int LegacyJoystick::attached_count() const {
    return int(devices_[0].attached)+int(devices_[1].attached);
}

std::uint32_t LegacyJoystick::axis_x(int number) const {
    const Device &d=devices_[device_index(number)];
    return d.ignored ? 0 : d.x;
}

std::uint32_t LegacyJoystick::axis_y(int number) const {
    const Device &d=devices_[device_index(number)];
    return d.ignored ? 0 : d.y;
}

int LegacyJoystick::pov_degrees(int number) const {
    const Device &d=devices_[device_index(number)];
    return d.ignored ? 0 : int(d.pov/100u);
}

int LegacyJoystick::last_press(int number) {
    Device &d=devices_[device_index(number)];
    if (d.ignored) return 0;
    std::uint32_t changed=d.current^d.previous;
    if (changed && signed_mask(d.previous)<signed_mask(d.current)) {
        d.last_press=0;
        // Last/highest changed bit, not the first pressed button. The DLL's
        // arithmetic-shift loop hangs if bit 31 is set; use a finite bit scan.
        while (changed) {
            ++d.last_press;
            changed >>= 1;
        }
    }
    return d.last_press;
}

std::uint32_t winmm_axis(float normalized) {
    // Handle NaN as centered and clamp out-of-range platform samples.
    if (!(normalized>=-1.0f && normalized<=1.0f)) {
        if (normalized<-1.0f) return 0;
        if (normalized>1.0f) return 65535;
        return 32767;
    }
    return static_cast<std::uint32_t>((double(normalized)+1.0)*32767.5);
}

std::uint32_t winmm_pov(int chowdren_degrees) {
    // Chowdren: right=0, up=90, counterclockwise. WinMM: up=0,
    // right=90, clockwise, in hundredths of a degree; centered=0xffff.
    if (chowdren_degrees<0) return 65535u;
    return static_cast<unsigned>((450-chowdren_degrees%360)%360)*100u;
}

} // namespace esa
