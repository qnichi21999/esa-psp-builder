#ifndef ESA_CHOWDREN_SOUNDPLAYER_ADAPTER_H
#define ESA_CHOWDREN_SOUNDPLAYER_ADAPTER_H
#include <string>
namespace esa {
void soundplayer_play(const std::string &name,int channel,int volume,int pan,int position_ms,int frequency);
void soundplayer_stop(const std::string &name);
}
#endif
