#if __has_include("chowconfig.h")
#include "chowconfig.h"
#endif
#include "psp_options.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#ifdef __PSP__
#include <pspctrl.h>
static_assert(PSP_CTRL_CROSS==0x4000 && PSP_CTRL_SQUARE==0x8000 &&
              PSP_CTRL_TRIANGLE==0x1000 && PSP_CTRL_CIRCLE==0x2000 &&
              PSP_CTRL_LTRIGGER==256 && PSP_CTRL_RTRIGGER==512 &&
              PSP_CTRL_UP==16 && PSP_CTRL_DOWN==64 &&
              PSP_CTRL_LEFT==128 && PSP_CTRL_RIGHT==32,"button layout");
#endif
namespace esa {
PspOptions::PspOptions():data{0,0,2,0,1,2,3,4,5} {}
int PspOptions::get(int k) const {return k>=0 && k<Count ? data[k] : -1;}
bool PspOptions::set(int k,int v){
    if(v<0 || v>=choices(k))return false;
    if(k>=Bind1){
        for(int i=Bind1;i<Count;i++)if(data[i]==v){
            std::swap(data[i],data[k]);return true;
        }
        return false;
    }
    data[k]=v;return true;
}
const char *PspOptions::label(int k) const {
    static const char *scale[]={"Pixel","Fit","Stretch"};
    static const char *mode[]={"Both","D-pad","Stick"};
    static const char *zone[]={"0%","10%","20%","30%","40%"};
#ifdef ESA_PSP_KEYS
    static const char *keys[]={"Cross","Square","Circle","R","Triangle","Select"};
#else
    static const char *keys[]={"Cross","Square","Circle","Triangle","L","R"};
#endif
    if(get(k)<0)return "";
    return (k==Scale?scale:k==Input?mode:k==Deadzone?zone:keys)[data[k]];
}
static unsigned char checksum(const unsigned char *p,int n){
    unsigned char crc=0;
    for(int i=0;i<n;++i){
        crc^=p[i];
        for(int b=0;b<8;++b)crc=(crc<<1)^((crc&128)?7:0);
    }
    return crc;
}
static bool read_options(const char *path,PspOptions &out){
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned char buf[PspOptions::Count+5];
    bool ok=fread(buf,1,sizeof buf,f)==sizeof buf && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if(!ok || memcmp(buf,"PSO1",4) || checksum(buf,sizeof buf))return false;
    PspOptions tmp;
    for(int i=0;i<PspOptions::Count;++i)if(!tmp.set(i,buf[i+4]))return false;
    for(int i=0;i<PspOptions::Count;++i)if(tmp.get(i)!=buf[i+4])return false;
    out=tmp;return true;
}
bool PspOptions::load(){
    return read_options("controls.psp",*this)||read_options("controls.bak",*this);
}
bool PspOptions::save() const {
    unsigned char buf[Count+5]={'P','S','O','1'};
    memcpy(buf+4,data,Count);
    buf[Count+4]=checksum(buf,Count+4);
    FILE *f=fopen("controls.tmp","wb");if(!f)return false;
    bool ok=fwrite(buf,1,sizeof buf,f)==sizeof buf;
    if(fclose(f)||!ok)return false;
    PspOptions check;
    if(!read_options("controls.tmp",check))return false;
    if(read_options("controls.psp",check)){
        remove("controls.bak");
        if(rename("controls.psp","controls.bak"))return false;
    }else remove("controls.psp");
    return rename("controls.tmp","controls.psp")==0;
}
static unsigned axis(int value,int zone){
    const int d=value-128,limit=d<0?128:127,dead=limit*zone/10;
    if(d>=-dead&&d<=dead)return 32767;
    return d<0 ? 32767-(-d-dead)*32767/(limit-dead) :
                 32767+(d-dead)*32768/(limit-dead);
}
JoystickSample PspOptions::sample(unsigned b,unsigned char lx,unsigned char ly) const {
#ifdef ESA_PSP_KEYS
    static const unsigned masks[]={0x4000,0x8000,0x2000,512,0x1000,1};
#else
    static const unsigned masks[]={0x4000,0x8000,0x2000,0x1000,256,512};
#endif
    JoystickSample s;s.attached=true;
    for(int i=0;i<6;++i)if(b&masks[data[Bind1+i]])s.buttons|=1u<<i;
    int x=!!(b&32)-!!(b&128), y=!!(b&64)-!!(b&16);
    if(data[Input]==2)x=y=0;
    const bool digital=data[Input]==1||x||y;
    s.x=digital?unsigned(32767+x*32767+(x>0)):axis(lx,data[Deadzone]);
    s.y=digital?unsigned(32767+y*32767+(y>0)):axis(ly,data[Deadzone]);
    static const unsigned pov[]={31500,0,4500,27000,65535,9000,22500,18000,13500};
    s.pov=pov[(y+1)*3+x+1];return s;
}
bool PspOptions::present(const std::uint32_t *src,int w,int h,std::uint32_t *dst) const {
    if(!src||!dst||w<1||h<1||w>2048||h>2048)return false;
    int a=480,b=272;
    int zoom=std::min(a/w,b/h);
    if(data[Scale]==0&&zoom){a=w*zoom;b=h*zoom;}
    else if(data[Scale]!=2){
        if(w*b>h*a)b=std::max(1,h*a/w);
        else a=std::max(1,w*b/h);
    }
    int left=(480-a)/2,top=(272-b)/2;
    int col[480];
    for(int i=0;i<a;++i)col[i]=i*w/a;
    for(int y=0;y<272;++y,dst+=512){
        if(y<top||y>=top+b){std::fill(dst,dst+480,0xff000000u);continue;}
        std::fill(dst,dst+left,0xff000000u);
        const auto *line=src+((y-top)*h/b)*w;
        for(int i=0;i<a;++i)dst[left+i]=line[col[i]];
        std::fill(dst+left+a,dst+480,0xff000000u);
    }
    return true;
}
}
