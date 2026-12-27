#include "soundplayer_adapter.h"
#include "sound_player.h"
#include "media.h"
#include "esa_sound_names.h"

namespace esa {
namespace {
class ChowdrenSoundBackend : public SoundPlayerBackend {
public:
    bool has_sound(int id) const {return id>=0 && id<SOUND_COUNT && media.sounds[id]!=0;}
    bool playing(int channel) const {return media.is_channel_playing(channel);}
    int channel_sound(int channel) const {
        return media.channels[channel].is_invalid() ? -1 : int(media.channels[channel].id);
    }
    void start(int id,int channel,int volume,int pan,std::uint32_t position,int frequency) {
        Channel &slot=media.channels[channel];
        // Set fields before play: Channel::play applies these to the newly
        // loaded source. Zero frequency keeps its native sample rate.
        slot.volume=volume;slot.pan=pan;slot.frequency=frequency;
        media.play_id(id,channel,1);
        slot.set_position(position);
    }
    void stop(int channel) {media.stop_channel(channel);}
};
}
void soundplayer_play(const std::string &name,int channel,int volume,int pan,int position,int frequency) {
    ChowdrenSoundBackend backend;
    play_named_sound(backend,esa_sound_names,esa_sound_name_count,name,channel,volume,pan,position,frequency);
}
void soundplayer_stop(const std::string &name) {
    ChowdrenSoundBackend backend;
    stop_named_sound(backend,esa_sound_names,esa_sound_name_count,name);
}
}
