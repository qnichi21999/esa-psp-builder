#pragma once
#include <pspgu.h>
#include <pspkernel.h>
#include <psppower.h>
// Display buffers are owned by console.cpp. GU only writes the selected back page.
namespace {
alignas(64) unsigned scale_commands[2048];
struct ScaleVertex {float u,v,x,y,z;};
bool begin_scale(const std::uint32_t *src,std::uint32_t *dst,int mode){
    static int ready=-1;
    static int last_mode[2]={-1,-1};
    if(ready<0){
        ready=sceGuInit()>=0;
        if(!ready)return false;
        sceGuStart(GU_DIRECT,scale_commands);
        sceGuDrawBuffer(GU_PSM_8888,0,512);
        sceGuOffset(2048-240,2048-136);
        sceGuViewport(2048,2048,480,272);
        sceGuScissor(0,0,480,272);sceGuEnable(GU_SCISSOR_TEST);
        sceGuDisable(GU_BLEND);sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_CULL_FACE);
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexMode(GU_PSM_8888,0,0,0);
        sceGuTexFilter(GU_NEAREST,GU_NEAREST);
        sceGuTexFunc(GU_TFX_REPLACE,GU_TCC_RGBA);
        sceGuTexWrap(GU_CLAMP,GU_CLAMP);
        sceGuFinish();sceGuSync(0,0);
    }
    if(!ready)return false;
    sceKernelDcacheWritebackRange(src,160*128*4);
    sceGuStart(GU_DIRECT,scale_commands);
    sceGuDrawBufferList(GU_PSM_8888,(void*)(uintptr_t(dst)-0x44000000u),512);
    // Both pages are dedicated to scaling. Only a mode change can expose
    // pixels that belonged to an older viewport.
    unsigned page=uintptr_t(dst)==0x44000000u?0:1;
    if(last_mode[page]!=mode){
        sceGuClearColor(0xff000000);sceGuClear(GU_COLOR_BUFFER_BIT);
        last_mode[page]=mode;
    }
    sceGuTexFlush();sceGuTexImage(0,256,128,160,src);
    int w=mode==0?320:mode==1?340:480,h=mode==0?256:272;
    auto *v=(ScaleVertex*)sceGuGetMemory(10*sizeof(ScaleVertex));
    for(int i=0;i<5;i++){
        v[i*2]={float(i*32),0,float((480-w)/2+i*w/5),float((272-h)/2),0};
        v[i*2+1]={float((i+1)*32),128,float((480-w)/2+(i+1)*w/5),float((272+h)/2),0};
    }
    sceGuDrawArray(GU_SPRITES,GU_TEXTURE_32BITF|GU_VERTEX_32BITF|GU_TRANSFORM_2D,10,nullptr,v);
    sceGuFinish();
    return true;
}
void end_scale(){sceGuSync(0,0);}
}
