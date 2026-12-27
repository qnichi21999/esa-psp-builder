// Included once from console.cpp. Keep gameplay records in RAM between
// flushes instead of reopening the Memory Stick for each scene marker.
#include "esa_perf.h"
#include "perf_window.h"
#include "audio.h"
#include <malloc.h>
#ifdef ESA_PCM_BANK
unsigned esa_evicted_frames();
#endif
namespace esa_perf {
namespace {
struct Context {int scene,rx,ry,x,y;};
Context current={-1,0,0,-1,-1},previous={-1,0,0,-1,-1};
int maxY=-1;
Sample sample={};
Window window;
unsigned started=0,events=0,draw=0,prior=0;
bool active=false;
unsigned total=0,checkpoint=300;
char logBuffer[16*1024];
size_t used=0;
void flush(){
    if(!used)return;
    FILE *f=fopen("ESA_BOOT.TXT","a");
    if(f){
        fwrite(logBuffer,1,used,f);
        fclose(f);
    }
    used=0;
}
void report(){
    auto &w=window;
    if(!w.count)return;
    if(sizeof logBuffer-used<512)flush();
    unsigned released=0;
#ifdef ESA_PCM_BANK
    released=esa_evicted_frames();
#endif
    int n=snprintf(logBuffer+used,sizeof logBuffer-used,
        "perf frame=%u scene=%d room=%d,%d n=%u MHz=%d fps_x10=%u "
        "logic_us=%u events_us=%u draw_us=%u audio_us=%u present_us=%u wait_us=%u "
        "p95_us=%u max_us=%u max_work_us=%u over_budget=%u over25ms=%u "
        "reads=%u KiB=%u io_us=%u underruns=%u heap_KiB=%u free_sys_KiB=%u "
        "player=%d,%d max_y=%d evicted=%u\n",
        total,previous.scene,previous.rx,previous.ry,w.count,scePowerGetCpuClockFrequencyInt(),w.fps10(),
        w.avg(w.logic),w.avg(w.events),w.avg(w.draw),w.avg(w.audio),w.avg(w.scale),w.avg(w.wait),
        w.p95(),w.max_us,w.max_work,w.late,w.over25,w.reads,w.bytes/1024,w.avg(w.io),
        w.underflows,unsigned(mallinfo().uordblks/1024),unsigned(sceKernelTotalFreeMemSize()/1024),
        previous.x,previous.y,maxY,released);
    if(n>0&&size_t(n)<sizeof logBuffer-used)used+=n;
    maxY=-1;
    window=Window();
}
}
void station(unsigned elapsed,bool ok){
    // Buffer the measurement. Never flush the log on the save frame.
    if(sizeof logBuffer-used<128)return;
    int n=snprintf(logBuffer+used,sizeof logBuffer-used,
        "station frame=%u room=%d,%d save_us=%u slot_ok=%d\n",
        total,current.rx,current.ry,elapsed,int(ok));
    if(n>0 && size_t(n)<sizeof logBuffer-used)used+=n;
}
void begin(){
    started=sceKernelGetSystemTimeLow();
    sample=Sample();
    draw=events=started;
    active=true;
}
void events_start(){events=sceKernelGetSystemTimeLow();}
void draw_start(int scene,int rx,int ry,int x,int y){
    current={scene,rx,ry,x,y};
    draw=sceKernelGetSystemTimeLow();
}
void read(unsigned amount,unsigned us){if(active){++sample.reads;sample.bytes+=amount;sample.io+=us;}}
void io(unsigned us){if(active)sample.io+=us;}
void audio(unsigned us){sample.audio+=us;}
void finish(unsigned before_present,unsigned vblank,unsigned present_end,unsigned end){
    if(!active)return;
    active=false;
    sample.elapsed=end-(prior?prior:started);
    prior=end;
    sample.logic=draw-started;
    sample.events=draw-events;
    sample.draw=before_present-draw;
    sample.scale=present_end-before_present-vblank-sample.audio;
    sample.wait=vblank+end-present_end;
    sample.underflows=ChowdrenAudio::take_underruns();
    const bool sceneChange=previous.scene!=current.scene;
    if(sceneChange||previous.rx!=current.rx||previous.ry!=current.ry){
        report();
        // A synchronous Memory Stick write can take several frames. Save a
        // full play session on leaving gameplay, or free space between rooms
        // when the buffer is nearly full. report() also bounds long fights.
        if((sceneChange && previous.scene==2) || used>=sizeof logBuffer*3/4)
            flush();
    }
    previous=current;
    if(current.y>maxY)maxY=current.y;
    window.add(sample,FRAMERATE);
    ++total;
    // Keep the old sample boundaries without disk I/O every 20 seconds.
    if(window.count>=550 || total==checkpoint)report();
    if(total==checkpoint)checkpoint+=total==300?600:1100;
}
void complete(){report();flush();}
}
