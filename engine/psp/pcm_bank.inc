// Compiled into audio.cpp only for validated ESA PCM archives. The sound
// thread only drains the FIFO. All file and cache operations stay on the
// game thread, and no playing voice retains a pointer across a cache miss.
namespace {
struct PcmEntry {
    unsigned offset,frames;
    unsigned short rate;
    unsigned char channels,resident;
};
#include "esa_pcm_index.h"
static_assert(sizeof(pcmIndex)/sizeof(*pcmIndex)==SOUND_COUNT,"Incorrect sound bank");
AssetFile bank;
short *hotBuffer=nullptr;
const short *hotSamples[SOUND_COUNT]={};
constexpr unsigned pageBytes=16384;
struct Page {
    unsigned offset,stamp;
    alignas(64) short pcm[pageBytes/2];
};
Page pages[16];
unsigned age=0;
unsigned nextRead=0;
bool bank_read(unsigned offset,short *dest,unsigned amount){
    if(offset!=nextRead && !bank.seek(offset))return false;
    const unsigned got=bank.read(dest,amount);
    nextRead=offset+got;
    return got==amount;
}
class BankVoice final:public SoundBase {
    const PcmEntry &entry;
    const short *pinned;
    const short *span(unsigned first,unsigned &num) override{
        num=frames-first;
        if(pinned)return pinned+first*channels;
        const unsigned byte=first*channels*2;
        const unsigned within=byte&(pageBytes-1);
        const unsigned start=entry.offset+byte-within;
        num=std::min(num,(pageBytes-within)/(channels*2));
        Page *old=pages;
        for(auto &page:pages){
            if(page.offset==start){
                page.stamp=++age;
                return page.pcm+within/2;
            }
            if(page.stamp<old->stamp)old=&page;
        }
        old->offset=0;
        const unsigned bytes=std::min(pageBytes,(frames-first)*channels*2+within);
        if(!bank_read(start,old->pcm,bytes))return nullptr;
        old->offset=start;
        old->stamp=++age;
        return old->pcm+within/2;
    }
public:
    explicit BankVoice(unsigned id):entry(pcmIndex[id]),pinned(hotSamples[id]){
        rate=speed=entry.rate;
        frames=entry.frames;
        channels=entry.channels;
        closed=!frames||!bank.is_open();
    }
};
}
void open_pcm_bank(){
    bank.open();
    if(!bank.is_open())return;
    nextRead=age=0;
    for(auto &page:pages)page.offset=page.stamp=0;
    hotBuffer=static_cast<short*>(malloc(residentBytes));
    if(!hotBuffer)return; // All sounds can also use the shared stream cache.
    short *ptr=hotBuffer;
    for(unsigned i=0;i<SOUND_COUNT;++i){
        auto &e=pcmIndex[i];
        if(!e.resident)continue;
        unsigned n=e.frames*e.channels;
        if(bank_read(e.offset,ptr,n*2))hotSamples[i]=ptr;
        ptr+=n;
    }
}
void close_pcm_bank(){
    bank.close();
    for(auto &ptr:hotSamples)ptr=nullptr;
    free(hotBuffer);
    hotBuffer=nullptr;
}
SoundBase *play_pcm(unsigned id){return id<SOUND_COUNT?new BankVoice(id):nullptr;}
