#include "platform.h"
#include "chowconfig.h"
#include "render.h"
#include "psp_session.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspctrl.h>
#include <ctime>
#include <cstdio>
#ifdef ESA_PSP_KEYS
#include "esa_perf.inc"
#endif
namespace {
volatile bool quit=false;
bool vsync=true;
unsigned page=0;
bool single=false;
void record(const char *event,int code){
    FILE *f=fopen("ESA_BOOT.TXT","a");
    if(f){fprintf(f,"%s %08x\n",event,unsigned(code));fclose(f);}
}
unsigned long long start;
int exit_requested(int,int,void *){quit=true;return 0;}
int listen(SceSize,void *){
    int callback=sceKernelCreateCallback("home",exit_requested,nullptr);
    if(callback>=0){
        sceKernelRegisterExitCallback(callback);
        sceKernelSleepThreadCB();
    }
    return 0;
}
}
void platform_init(){
#ifdef ESA_PSP_KEYS
    int power=scePowerSetClockFrequency(333,333,166);
    if(power<0)record("clock request failed",power);
#endif
    start=sceKernelGetSystemTimeWide();
    int thread=sceKernelCreateThread("exit listener",listen,0x11,4096,0,nullptr);
    if(thread>=0)sceKernelStartThread(thread,0,nullptr);
    sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}
void platform_exit(){sceKernelExitGame();}
bool platform_display_closed(){return quit;}
void platform_create_display(bool){
    int result=sceDisplaySetMode(0,480,272);
    if(result<0)record("display mode",result);
    if(result<0)quit=true;
}
void platform_get_screen_size(int *w,int *h){*w=480;*h=272;}
void platform_get_size(int *w,int *h){platform_get_screen_size(w,h);}
double platform_get_time(){return (sceKernelGetSystemTimeWide()-start)/1000000.;}
unsigned platform_get_global_time(){return unsigned(std::time(nullptr));}
const DateTime &platform_get_datetime(){
    static DateTime d={};
    std::time_t now=std::time(nullptr);
    if(auto *t=std::localtime(&now))
        d={t->tm_sec,t->tm_min,t->tm_hour,t->tm_mday,t->tm_mon,t->tm_year,t->tm_wday,t->tm_yday};
    return d;
}
void platform_sleep(double sec){
    if(sec>0)sceKernelDelayThread(unsigned(std::min(sec,4000.)*1000000.));
}
void platform_set_vsync(bool value){vsync=value;}
bool platform_get_vsync(){return vsync;}
void platform_begin_draw(){Render::disable_scissor();Render::set_offset(0,0);}
#ifdef ESA_PSP_KEYS
#include "esa/letters.h"
#endif
void platform_swap_buffers(){
#ifdef ESA_PSP_KEYS
    esa::draw_letters();
#endif
    const unsigned stride=512*272*4;
    unsigned address=0x04000000u+page*stride;
    auto *frame=reinterpret_cast<std::uint32_t *>(address|0x40000000u);
#ifdef ESA_PSP_KEYS
    // CPU rendering uses RAM. Only the final scale needs the previous front page.
    static int queued=-1;
    static unsigned due=0,remainder=0;
    const unsigned before=sceKernelGetSystemTimeLow();
    if(!single && queued==sceDisplayGetVcount())sceDisplayWaitVblankStart();
    const unsigned vblank=sceKernelGetSystemTimeLow()-before;
#endif
    if(!psp_present(frame)){record("present failed",-1);quit=true;return;}
    if(single){
#ifdef ESA_PSP_KEYS
        const unsigned present=sceKernelGetSystemTimeLow();
#endif
        sceDisplayWaitVblankStart();
#ifdef ESA_PSP_KEYS
        esa_perf::finish(before,vblank,present,sceKernelGetSystemTimeLow());
#endif
        return;
    }
    int rc=sceDisplaySetFrameBuf(reinterpret_cast<void*>(address),512,
        PSP_DISPLAY_PIXEL_FORMAT_8888,PSP_DISPLAY_SETBUF_NEXTFRAME);
    if(rc<0){
        record("queued buffer failed",rc);
        page=0;
        sceDisplayWaitVblankStart();
        rc=sceDisplaySetFrameBuf(reinterpret_cast<void*>(0x04000000u),512,
            PSP_DISPLAY_PIXEL_FORMAT_8888,PSP_DISPLAY_SETBUF_IMMEDIATE);
        record("single buffer",rc);
        single=rc>=0;
        if(!single)quit=true;
        return;
    }
#ifdef ESA_PSP_KEYS
    queued=sceDisplayGetVcount();
    // Pace the CPU independently of scanout. Never accumulate a room-load debt.
    const unsigned end=sceKernelGetSystemTimeLow();
    // Signed differences are wrap-safe for normal frame intervals.
    if(!due || int(end-due)>20000 || int(due-end)>20000)due=end;
    if(vsync && int(due-end)>0)sceKernelDelayThread(due-end);
    due+=1000000/FRAMERATE;
    remainder+=1000000%FRAMERATE;
    if(remainder>=FRAMERATE){++due;remainder-=FRAMERATE;}
    esa_perf::finish(before,vblank,end,sceKernelGetSystemTimeLow());
#else
    sceDisplayWaitVblankStart();
#endif
    page^=1;
}
bool platform_has_error(){return quit;}
void platform_get_mouse_pos(int *x,int *y){*x=-1;*y=-1;}
void platform_set_fullscreen(bool){ /* PSP always uses its native display mode. */ }
void platform_prepare_frame_change(){
    Render::disable_effect();
    Render::disable_scissor();
    Render::set_offset(0,0);
    Render::enable_blend();
}
// PSP has a single foreground display and no system mouse cursor.
bool platform_has_focus(){return !quit;}
void platform_show_mouse(){}
void platform_hide_mouse(){}
