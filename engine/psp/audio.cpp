#include "audio.h"
#include <vorbis/vorbisfile.h>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <atomic>
#ifdef __PSP__
#include <pspaudiolib.h>
#endif
namespace ChowdrenAudio {
namespace {
unsigned le16(const unsigned char *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
unsigned le32(const unsigned char *p){return le16(p)|(le16(p+2)<<16);}
SoundBase *voices[32]={};
int master=1024;
constexpr unsigned block=1024;
short queue[3][block*2];
std::atomic<unsigned> head(0),tail(0),underruns(0);
unsigned read_at=0;
}
#ifdef ESA_PCM_BANK
#include "pcm_bank.inc"
#endif
struct Decoder {
    FSFile &file;
    size_t base,size,position=0;
    unsigned rate=0,channels=0,frames=0,bits=0;
    OggVorbis_File ogg={};
    bool opened=false;
    static size_t read(void *p,size_t unit,size_t n,void *opaque){
        Decoder &d=*static_cast<Decoder*>(opaque);
        if(!unit)return 0;
        size_t bytes=std::min(n,(d.size-d.position)/unit)*unit;
        if(!bytes)return 0;
        size_t got=d.file.read(p,bytes);
        d.position+=got;
        return got/unit;
    }
    static int seek(void *opaque,ogg_int64_t offset,int origin){
        Decoder &d=*static_cast<Decoder*>(opaque);
        ogg_int64_t start=origin==SEEK_SET?0:origin==SEEK_CUR?d.position:d.size;
        if(offset< -start||offset>ogg_int64_t(d.size)-start)return -1;
        if(!d.file.seek(d.base+size_t(start+offset)))return -1;
        d.position=size_t(start+offset);return 0;
    }
    static long tell(void *opaque){return static_cast<Decoder*>(opaque)->position;}
    Decoder(FSFile &f,Media::AudioType type,size_t bytes):file(f),base(f.tell()),size(bytes){
        size_t total=f.get_size();
        if(base>total||!size||size>total-base||size>0x7fffffff)return;
        if(type==Media::OGG){
            ov_callbacks ops={read,seek,nullptr,tell};
            if(ov_open_callbacks(this,&ogg,nullptr,0,ops))return;
            opened=true;
            auto info=ov_info(&ogg,-1);
            auto length=ov_pcm_total(&ogg,-1);
            if(!info||ov_streams(&ogg)!=1||length<1||length>0x7fffffff)return;
            channels=info->channels;rate=info->rate;frames=unsigned(length);
        }else if(type==Media::WAV){
            unsigned char h[16];
            if(size<12||read(h,1,12,this)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return;
            while(size-position>=8&&read(h,1,8,this)==8){
                unsigned n=le32(h+4);
                if(n>size-position)return;
                size_t next=position+n+(n&1);
                if(!memcmp(h,"fmt ",4)){
                    if(n<16||read(h,1,16,this)!=16||le16(h)!=1)return;
                    channels=le16(h+2);rate=le32(h+4);bits=le16(h+14);
                    if((bits!=8&&bits!=16)||!channels||channels>2||le16(h+12)!=channels*bits/8)return;
                }else if(!memcmp(h,"data",4)&&bits){
                    base+=position;size=n;position=0;frames=n/(channels*bits/8);break;
                }
                if(seek(this,next,SEEK_SET))return;
            }
        }
        if(!channels||channels>2||rate<1000||rate>192000)frames=0;
    }
    ~Decoder(){if(opened)ov_clear(&ogg);}
    unsigned decode(short *out,unsigned first,unsigned num){
        if(first>=frames)return 0;
        num=std::min(num,frames-first);
        if(opened){
            if(ov_pcm_tell(&ogg)!=first && ov_pcm_seek(&ogg,first))return 0;
            int got=0,total=num*channels*2,section=0;
            while(got<total){
                long n=ov_read(&ogg,reinterpret_cast<char*>(out)+got,total-got,0,2,1,&section);
                if(n<=0)break;
                got+=int(n);
            }
            return got/(channels*2);
        }
        const size_t offset=size_t(first)*channels*(bits/8);
        if(position!=offset && seek(this,offset,SEEK_SET))return 0;
        unsigned got=read(out,bits/8,num*channels,this);
        if(bits==8)for(unsigned i=got;i>0;--i)out[i-1]=(int(reinterpret_cast<unsigned char*>(out)[i-1])-128)*256;
        return got/channels;
    }
};
Sample::Sample(FSFile &fp,Media::AudioType type,size_t bytes){
    Decoder d(fp,type,bytes);
    if(!d.frames||d.frames>524288/d.channels)return;
    rate=d.rate;channels=d.channels;
    pcm=static_cast<short*>(malloc(d.frames*channels*2));
    if(pcm)frames=d.decode(pcm,0,d.frames);
}
Sample::~Sample(){free(pcm);}
Sound::Sound(const Sample &s):data(s.pcm){
    rate=speed=s.rate;channels=s.channels;frames=s.frames;closed=!frames;
}
void SoundStream::init(Media::AudioType type,size_t size){
    if(!file.is_open())return;
    decoder=new Decoder(file,type,size);
    frames=decoder->frames;channels=decoder->channels;speed=rate=decoder->rate;closed=!frames;
}
SoundStream::SoundStream(const std::string &name,Media::AudioType type,size_t size){
    file.open(name.c_str(),"rb");init(type,size);
}
SoundStream::SoundStream(size_t offset,Media::AudioType type,size_t size){
    file.open();if(file.is_open()&&file.seek(offset))init(type,size);
}
SoundStream::~SoundStream(){delete decoder;}
const short *SoundStream::span(unsigned i,unsigned &available){
    if(i<begin||i-begin>=count){
        begin=i;count=decoder->decode(buffer,i,2048/channels);
        if(!count)return nullptr;
    }
    available=count-(i-begin);
    return buffer+(i-begin)*channels;
}
SoundBase::~SoundBase(){for(auto &p:voices)if(p==this)p=nullptr;}
void SoundBase::play(){
    if(closed)return;
    for(auto p:voices)if(p==this){state=Playing;return;}
    for(auto &p:voices)if(!p||p->get_status()==Stopped){p=this;state=Playing;return;}
}
void SoundBase::set_volume(double v){gain=int(std::max(0.,std::min(1.,v))*1024);}
void SoundBase::set_pan(double v){pan=int(std::max(-1.,std::min(1.,v))*1024);}
void SoundBase::set_frequency(double f){speed=f>=1&&f<=192000?unsigned(f):rate;}
void SoundBase::set_playing_offset(double t){
    position=unsigned(std::max(0.,std::min(get_duration(),t))*rate+0.5);
    frac=0;
}
double SoundBase::get_playing_offset()const{
    return rate?(double(position)*44100+frac)/44100/rate:0;
}
void SoundBase::add(int *out,unsigned n){
    if(state!=Playing)return;
    const int l=gain*(1024-std::max(0,pan))/1024,r=gain*(1024+std::min(0,pan))/1024;
    while(n){
        if(position>=frames){
            if(!loop){position=frames;frac=0;state=Stopped;return;}
            position%=frames;
        }
        unsigned available=0;
        const short *p=span(position,available);
        if(!p||!available){state=Stopped;return;}
        if(speed==22050 && frac<22050 && n>=2){
            // The port's PCM music and most effects are half the output rate.
            // One gain calculation per source frame, no divisions for timing.
            unsigned take=std::min(n/2,available);
            n-=2*take;position+=take;
            if(channels==2){
                for(;take;--take,p+=2,out+=4){
                    int a=p[0]*l/1024,b=p[1]*r/1024;
                    out[0]+=a;out[1]+=b;out[2]+=a;out[3]+=b;
                }
            }else{
                for(;take;--take,++p,out+=4){
                    int a=*p*l/1024,b=*p*r/1024;
                    out[0]+=a;out[1]+=b;out[2]+=a;out[3]+=b;
                }
            }
        }else if(speed==44100){
            unsigned take=std::min(n,available);
            n-=take;position+=take;
            for(;take;--take,p+=channels,out+=2){
                out[0]+=p[0]*l/1024;
                out[1]+=p[channels-1]*r/1024;
            }
        }else{
            // A pitch change can leave the cursor between samples. Preserve
            // that remainder on both loop and page boundaries.
            const unsigned origin=position;
            do{
                auto *q=p+(position-origin)*channels;
                out[0]+=q[0]*l/1024;out[1]+=q[channels-1]*r/1024;
                out+=2;--n;
                frac+=speed;
                while(frac>=44100){frac-=44100;++position;}
            }while(n && position-origin<available && speed!=22050);
        }
    }
    if(position>=frames){
        if(loop)position%=frames;
        else{position=frames;frac=0;state=Stopped;}
    }
}
double Listener::get_volume(){return master/1024.;}
void Listener::set_volume(double v){master=int(std::max(0.,std::min(1.,v))*1024);}
void mix_audio(short *out,unsigned n){
    while(n){
        unsigned size=std::min(n,256u);
        int mix[512]={};
        for(auto p:voices)if(p && p->get_status()==SoundBase::Playing)p->add(mix,size);
        for(unsigned i=0;i<size*2;++i)*out++=short(std::max(-32768,std::min(32767,mix[i]*master/1024)));
        n-=size;
    }
}
// Single producer on the game thread. The PSP callback never touches a decoder.
void pump_audio(){
    unsigned i=head.load();
    for(int pending=0;pending<2;++pending){
        unsigned next=(i+1)%3;if(next==tail.load())break;
        mix_audio(queue[i],block);head.store(next);i=next;
    }
}
void consume_audio(short *out,unsigned n){
    while(n){
        unsigned i=tail.load();
        if(i==head.load()){memset(out,0,n*4);++underruns;return;}
        unsigned take=std::min(n,block-read_at);
        memcpy(out,queue[i]+read_at*2,take*4);
        out+=take*2;n-=take;read_at+=take;
        if(read_at==block){read_at=0;tail.store((i+1)%3);}
    }
}
unsigned take_underruns(){return underruns.exchange(0);}
#ifdef __PSP__
static void callback(void *out,unsigned n,void *){consume_audio(static_cast<short*>(out),n);}
#endif
void open_audio(){
    head=0;tail=0;read_at=0;underruns=0;
#ifdef __PSP__
    pspAudioInit();pspAudioSetChannelCallback(0,callback,nullptr);
#endif
}
void close_audio(){
#ifdef __PSP__
    pspAudioEnd();
#endif
}
}
