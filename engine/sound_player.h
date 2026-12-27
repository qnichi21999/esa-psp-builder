#ifndef ESA_SOUND_PLAYER_H
#define ESA_SOUND_PLAYER_H
#include <cstddef>
#include <cstdint>
#include <string>

namespace esa {
struct SoundName { const char *name; int id; };
// Device-independent policy. A backend can use native PSP audio, Chowdren
// channels, or an isolated recorder in tests; it must not allocate extra slots.
class SoundPlayerBackend {
public:
    virtual ~SoundPlayerBackend() {}
    virtual bool has_sound(int id) const=0;
    virtual bool playing(int channel) const=0;
    virtual int channel_sound(int channel) const=0;
    virtual void start(int id,int channel,int volume,int pan,
        std::uint32_t position_ms,int frequency)=0;
    virtual void stop(int channel)=0;
};
int find_sound_id(const SoundName *names,std::size_t count,const std::string &name);
int play_named_sound(SoundPlayerBackend &backend,const SoundName *names,std::size_t count,
    const std::string &name,int channel,int volume,int pan,int position_ms,int frequency);
void stop_named_sound(SoundPlayerBackend &backend,const SoundName *names,std::size_t count,
    const std::string &name);
}
#endif
