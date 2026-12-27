#pragma once
#if defined(__PSP__) && defined(ESA_PSP_KEYS)
#include <pspkernel.h>
namespace esa_perf {
void begin();
void station(unsigned elapsed,bool ok);
void events_start();
void draw_start(int scene,int rx,int ry,int x=-1,int y=-1);
void finish(unsigned before_present,unsigned vblank,unsigned present_end,unsigned end);
void complete();
void audio(unsigned us);
void read(unsigned amount,unsigned us);
void io(unsigned us);
struct ReadTime {
    const unsigned start=sceKernelGetSystemTimeLow();
    unsigned amount=0;
    ~ReadTime(){
        unsigned elapsed=sceKernelGetSystemTimeLow()-start;
        if(amount)read(amount,elapsed);
        else io(elapsed);
    }
};
}
#endif
