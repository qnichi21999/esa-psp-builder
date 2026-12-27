#include "sound_player.h"
#include <algorithm>

namespace esa {
namespace {
unsigned char lower_ascii(unsigned char c) { return c>='A' && c<='Z' ? c+32 : c; }
bool equal_name(const char *a,const char *b) {
    while (*a && *b) {
        if (lower_ascii(static_cast<unsigned char>(*a))!=lower_ascii(static_cast<unsigned char>(*b)))return false;
        ++a;++b;
    }
    return *a==*b;
}
}
int find_sound_id(const SoundName *names,std::size_t count,const std::string &name) {
    // MMFS2 ordinal 193 uses _stricmp, including C-string NUL termination.
    // All sound names in the supplied ESA bank are ASCII.
    for (std::size_t i=0;i<count;++i)if(equal_name(names[i].name,name.c_str()))return names[i].id;
    return -1;
}
int play_named_sound(SoundPlayerBackend &backend,const SoundName *names,std::size_t count,
    const std::string &name,int channel,int volume,int pan,int position_ms,int frequency) {
    // SoundPlayer 13 rejects channels outside 0..32 (0 = automatic).
    if(channel<0 || channel>32)return -1;
    int id=find_sound_id(names,count,name);
    if(id<0 || !backend.has_sound(id))return -1;
    if(channel==0) {
        for(channel=1;channel<=32;++channel)if(!backend.playing(channel-1))break;
        // Unlike Media::play(-1), the old extension drops the new sound if
        // every slot is busy. It never steals an already playing channel.
        if(channel==33)return -1;
    }
    --channel;
    volume=std::max(0,std::min(100,volume));
    pan=std::max(-100,std::min(100,pan));
    backend.start(id,channel,volume,pan,static_cast<std::uint32_t>(position_ms),frequency);
    return channel;
}
void stop_named_sound(SoundPlayerBackend &backend,const SoundName *names,std::size_t count,
    const std::string &name) {
    int id=find_sound_id(names,count,name);
    if(id<0)return;
    // MMFS2 ordinal 191 repeatedly finds/stops the same sample until none
    // remain. Media::stop_sample alone stops only its first matching slot.
    for(int channel=0;channel<32;++channel)if(backend.channel_sound(channel)==id)backend.stop(channel);
}
}
