#pragma once
#include "media.h"
#include <iostream>
#include <cstdint>

namespace ChowdrenAudio {
struct Decoder;
struct Sample {
    short *pcm=nullptr;
    unsigned frames=0,rate=0,channels=0;
    Sample(FSFile &,Media::AudioType,size_t);
    ~Sample();
    Sample(const Sample&)=delete;
};
class SoundBase {
public:
    enum Status {Stopped,Playing,Paused};
    bool closed=true;
    virtual ~SoundBase();
    void destroy(){delete this;}
    void play();
    void pause(){if(state==Playing)state=Paused;}
    Status get_status() const{return state;}
    void set_volume(double);
    void set_pan(double);
    void set_frequency(double);
    void set_loop(bool v){loop=v;}
    void set_playing_offset(double);
    double get_playing_offset() const;
    double get_duration() const{return rate?double(frames)/rate:0;}
    int get_sample_rate() const{return rate;}
    void add(int *,unsigned);
protected:
    Status state=Stopped;
    unsigned frames=0,rate=0,channels=0;
    bool loop=false;
    int gain=1024,pan=0;
    unsigned speed=0;
    unsigned position=0,frac=0;
    // Consecutive source frames, valid until the next span call.
    virtual const short *span(unsigned,unsigned &)=0;
};
class Sound:public SoundBase {
    const short *data;
    const short *span(unsigned i,unsigned &n) override{n=frames-i;return data+i*channels;}
public:
    explicit Sound(const Sample &);
};
class SoundStream:public SoundBase {
    AssetFile file;
    Decoder *decoder=nullptr;
    short buffer[2048];
    unsigned begin=0,count=0;
    const short *span(unsigned,unsigned &) override;
    void init(Media::AudioType,size_t);
public:
    SoundStream(const std::string &,Media::AudioType,size_t);
    SoundStream(size_t,Media::AudioType,size_t);
    ~SoundStream();
};
struct Listener {static double get_volume();static void set_volume(double);};
void open_audio();
void close_audio();
void mix_audio(short *,unsigned);
void pump_audio();
void consume_audio(short *,unsigned);
unsigned take_underruns();
#ifdef ESA_PCM_BANK
void open_pcm_bank();
void close_pcm_bank();
SoundBase *play_pcm(unsigned id);
#endif
}
