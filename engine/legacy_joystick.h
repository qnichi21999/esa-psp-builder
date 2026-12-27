#ifndef ESA_LEGACY_JOYSTICK_H
#define ESA_LEGACY_JOYSTICK_H
#include <cstdint>

namespace esa {

// The old joystick.mfx uses WinMM coordinates and two devices, unlike Joystick2.
// Platform code supplies one snapshot per update. No operating-system API here.
struct JoystickSample {
    bool attached;
    std::uint32_t buttons;
    std::uint32_t x, y, pov;
    JoystickSample() : attached(false), buttons(0), x(0), y(0), pov(65535) {}
};

class LegacyJoystick {
    struct Device {
        bool ignored;
        bool attached;
        std::uint32_t previous, current, x, y, pov;
        int last_press;
        Device() : ignored(false), attached(false), previous(0), current(0),
            x(0), y(0), pov(0), last_press(0) {}
    } devices_[2];
    // This is the actual branch in the extension, not an array index check.
    static int device_index(int number) { return number < 2 ? 0 : 1; }
    static std::uint32_t button_mask(int button) {
        return std::uint32_t(1) << ((static_cast<unsigned>(button)-1u)&31u);
    }
public:
    void update(int number, const JoystickSample &sample);
    void ignore(int number) { devices_[device_index(number)].ignored=true; }
    void restore(int number) { devices_[device_index(number)].ignored=false; }
    bool pressed(int number, int button) const;
    bool pressed_once(int number, int button) const;
    bool any_pressed_once(int number) const;
    bool attached(int number) const;
    int attached_count() const;
    std::uint32_t axis_x(int number) const;
    std::uint32_t axis_y(int number) const;
    int pov_degrees(int number) const;
    int last_press(int number);
};

// Translate the platform's normalized axes without the Joystick2 dead zone.
std::uint32_t winmm_axis(float normalized);
std::uint32_t winmm_pov(int chowdren_degrees);

} // namespace esa
#endif
