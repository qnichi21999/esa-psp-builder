// Included by Chowdren base/render.cpp. Textures use top-left, straight RGBA.
#include "render.h"
#include "chowconfig.h"
#if defined(ESA_PSP_KEYS) && defined(__PSP__)
#include "scale_gu.h"
#include "esa_perf.h"
#include <malloc.h>
#endif
#include "fbo.h"
#include "psp_session.h"
#include "tile_blit.h"
#ifdef ESA_PCM_BANK
#include "room_bank.h"
#endif
#ifdef __PSP__
#include "audio.h"
#endif
#include <cstdlib>
#include <cstring>
#include <cmath>

Framebuffer *current_fbo=nullptr;
namespace {
using Pixel=std::uint32_t;
struct Surface {int w,h;Pixel *pixels;PspAlpha alpha;mutable signed char offsetRows;};
Surface slots[4096]={};
unsigned hint=1;
Texture scratch=0;
bool linear_filter[4096]={};
unsigned char *tile_alpha[4096]={};
int clip[4],view[4];
bool clipped=false,blend=true;
int effect=Render::NONE;
Surface &target(){return slots[current_fbo?current_fbo->tex:0];}
Pixel rgba(Color c){return Pixel(c.r)|(Pixel(c.g)<<8)|(Pixel(c.b)<<16)|(Pixel(c.a)<<24);}
int clampi(int x,int limit){return x<0?0:x>=limit?limit-1:x;}
// Two independent lanes. Each weighted sum is <=65025, so the rounding
// correction cannot overflow into the next lane. Exact for all alpha values.
inline Pixel round255(Pixel v){
    v+=0x00800080u;
    return ((v+((v>>8)&0x00ff00ffu))>>8)&0x00ff00ffu;
}
inline Pixel mix(Pixel a,Pixel b,unsigned f){
    constexpr Pixel m=0x00ff00ffu;
    Pixel rb=(a&m)*(255-f)+(b&m)*f;
    Pixel ga=((a>>8)&m)*(255-f)+((b>>8)&m)*f;
    return round255(rb)|(round255(ga)<<8);
}
inline void blit(const Surface &s,Surface &t,int x,int y,int sx,int sy,int w,int h){
    const Pixel *src=s.pixels+sy*s.w+sx;
    Pixel *dst=t.pixels+y*t.w+x;
    if(!blend || s.alpha==PSP_OPAQUE){
        if(w==s.w && w==t.w){memcpy(dst,src,4*w*h);return;}
        for(int j=0;j<h;++j){
            if(w==8)memcpy(dst,src,32);
            else memcpy(dst,src,4*w);
            dst+=t.w;src+=s.w;
        }
    }else if(s.alpha==PSP_BINARY){
        for(int j=0;j<h;++j){
            for(int i=0;i<w;++i){
                Pixel c=src[i];
                if(c>>24)dst[i]=c;
            }
            dst+=t.w;src+=s.w;
        }
    }else if(s.alpha!=PSP_EMPTY){
        for(int j=0;j<h;++j){
            for(int i=0;i<w;++i){
                Pixel c=src[i];
                if((c>>24)==255)dst[i]=c;
                else if(c>>24)dst[i]=mix(dst[i],c|0xff000000u,c>>24);
            }
            dst+=t.w;src+=s.w;
        }
    }
}
void put(int x,int y,Pixel c){
    Surface &t=target();
    if(!t.pixels||x<0||y<0||x>=t.w||y>=t.h)return;
    if(clipped&&(x<clip[0]||y<clip[1]||x>=clip[2]||y>=clip[3]))return;
    Pixel &d=t.pixels[y*t.w+x];
    unsigned a=c>>24;
    if(effect==Render::INVERT)c^=0x00ffffffu;
    if(effect==Render::MONOCHROME){
        unsigned gray=((c&255)*77+((c>>8)&255)*150+((c>>16)&255)*29)>>8;
        c=(a<<24)|gray*0x010101u;
    }
    if(effect==Render::LAYERCOLOR||effect==Render::MULTIPLY||
       effect==Render::ADDITIVE||effect==Render::SUBTRACT){
        Pixel result=d&0xff000000u;
        for(int shift=0;shift<24;shift+=8){
            int src=(c>>shift)&255,dst=(d>>shift)&255;
            int value=effect==Render::ADDITIVE?std::min(255,src+dst):
                effect==Render::SUBTRACT?std::max(0,dst-src):(src*dst+127)/255;
            result|=Pixel(value)<<shift;
        }
        d=mix(d,result,effect==Render::LAYERCOLOR?255:a);
        return;
    }
    if(!blend||a==255)d=c;
    else if(a)d=mix(d,c|0xff000000u,a);
}
Pixel sample(const Surface &s,float x,float y,Pixel tint){
    auto pixel=[&](int i,int j){return s.pixels[clampi(j,s.h)*s.w+clampi(i,s.w)];};
    Pixel c;
    if(linear_filter[&s-slots]){
        x-=0.5f;y-=0.5f;
        int i=int(floorf(x)),j=int(floorf(y));
        unsigned fx=unsigned((x-i)*255+0.5f),fy=unsigned((y-j)*255+0.5f);
        c=mix(mix(pixel(i,j),pixel(i+1,j),fx),mix(pixel(i,j+1),pixel(i+1,j+1),fx),fy);
    }else c=pixel(int(x),int(y));
    if(tint==0xffffffffu)return c;
    Pixel out=0;
    for(int i=0;i<32;i+=8)out|=((((c>>i)&255)*((tint>>i)&255)+127)/255)<<i;
    return out;
}
// ESA Perspective2 uses Looki Offset with both amplitudes fixed at 10.
// Red and green encode signed displacements, never display colours. Keep
// the previous ten rows so shifted samples always come from the old scene.
void offset_map(Surface &dst,const Surface &map,int x,int y,int left,int top,int right,int bottom){
    constexpr int radius=10,rows=radius+1;
    static Pixel history[rows][WINDOW_WIDTH];
    if(dst.w>WINDOW_WIDTH || map.pixels==dst.pixels)return;
    static signed char delta[256];
    static bool ready=false;
    if(!ready){
        for(int i=0;i<256;++i){
            int d=(2*i-255)*radius;
            delta[i]=(d+(d<0?-127:127))/255;
        }
        ready=true;
    }
    // The volcanic heat map is constant across each scanline. Classify
    // immutable ESA maps once, then shift rows without resampling pixels.
    if(map.w==480 && map.h==384 && !map.offsetRows){
        map.offsetRows=1;
        for(int j=0;j<map.h && map.offsetRows==1;++j){
            const Pixel *line=map.pixels+j*map.w;
            if(delta[(line[0]>>8)&255])map.offsetRows=-1;
            for(int i=1;i<map.w;++i)
                if(line[i]!=line[0]){map.offsetRows=-1;break;}
        }
    }
    if(map.offsetRows==1){
        for(int j=top;j<bottom;++j){
            int dx=delta[map.pixels[(j-y)*map.w]&255];
            if(!dx)continue;
            Pixel *row=dst.pixels+j*dst.w;
            int lo=std::max(left,-dx),hi=std::min(right,dst.w-dx);
            if(lo<hi)memmove(row+lo,row+lo+dx,(hi-lo)*sizeof(Pixel));
            if(dx>0)std::fill(row+std::max(left,hi),row+right,row[dst.w-1]);
            else std::fill(row+left,row+std::min(right,lo),row[0]);
        }
        return;
    }
    for(int j=top;j<bottom;++j){
        Pixel *row=dst.pixels+j*dst.w;
        memcpy(history[j%rows],row,dst.w*sizeof(Pixel));
        const Pixel *src=map.pixels+(j-y)*map.w+(left-x);
        for(int i=left;i<right;++i){
            Pixel m=*src++;
            int dy=delta[(m>>8)&255],dx=delta[m&255];
            if(!(dx|dy))continue;
            int sy=clampi(j+dy,dst.h),sx=clampi(i+dx,dst.w);
            row[i]=(sy>=top && sy<=j ? history[sy%rows] : dst.pixels+sy*dst.w)[sx];
        }
    }
}

void rect(int x,int y,int x2,int y2,Pixel a,Pixel b,bool vertical,
          const Surface *s,float u,float v,float u2,float v2){
    if(x==x2||y==y2)return;
    x+=Render::offset[0]+view[0];x2+=Render::offset[0]+view[0];
    y+=Render::offset[1]+view[1];y2+=Render::offset[1]+view[1];
    int left=std::max(0,std::min(x,x2)),right=std::min(target().w,std::max(x,x2));
    int top=std::max(0,std::min(y,y2)),bottom=std::min(target().h,std::max(y,y2));
    if(clipped){
        left=std::max(left,clip[0]);right=std::min(right,clip[2]);
        top=std::max(top,clip[1]);bottom=std::min(bottom,clip[3]);
    }
    if(!target().pixels || left>=right || top>=bottom)return;
    if(effect==Render::OFFSET){
        if(s && s->w==x2-x && s->h==y2-y && u==0 && v==0 && u2==1 && v2==1)
            offset_map(target(),*s,x,y,left,top,right,bottom);
        return;
    }
    if(effect==Render::NONE){
        if(!s && a==b){
            unsigned alpha=a>>24;
            if(blend && alpha==0)return;
            for(int j=top;j<bottom;++j){
                Pixel *row=target().pixels+j*target().w;
                if(!blend || alpha==255)std::fill(row+left,row+right,a);
                else for(int i=left;i<right;++i)row[i]=mix(row[i],a|0xff000000u,alpha);
            }
            return;
        }
        if(s && s->pixels!=target().pixels && a==0xffffffffu &&
           u>=0 && v>=0 && u2<=1.00001f && v2<=1.00001f &&
           x2>x && y2>y && std::fabs((u2-u)*s->w-(x2-x))<0.001f &&
           std::fabs((v2-v)*s->h-(y2-y))<0.001f &&
           int(u*s->w+0.5f)+x2-x<=s->w && int(v*s->h+0.5f)+y2-y<=s->h &&
           std::fabs(u*s->w-int(u*s->w+0.5f))<0.001f &&
           std::fabs(v*s->h-int(v*s->h+0.5f))<0.001f){
            const int sx=int(u*s->w+0.5f),sy=int(v*s->h+0.5f);
            blit(*s,target(),left,top,left-x+sx,top-y+sy,right-left,bottom-top);
            return;
        }
    }
    float du=s?(u2-u)*s->w/(x2-x):0,dv=s?(v2-v)*s->h/(y2-y):0;
    for(int j=top;j<bottom;++j){
        float sy=s?v*s->h+(j-y+0.5f)*dv:0;
        for(int i=left;i<right;++i){
            Pixel c=a;
            if(s)c=sample(*s,u*s->w+(i-x+0.5f)*du,sy,a);
            else if(a!=b)c=mix(a,b,unsigned(255*(vertical?(j-y+0.5f)/(y2-y):(i-x+0.5f)/(x2-x))));
            put(i,j,c);
        }
    }
}
}
void Render::init(){
    free(slots[0].pixels);
#if defined(ESA_PSP_KEYS) && defined(__PSP__)
    slots[0]={WINDOW_WIDTH,WINDOW_HEIGHT,(Pixel*)memalign(64,WINDOW_WIDTH*WINDOW_HEIGHT*sizeof(Pixel))};
    if(slots[0].pixels)memset(slots[0].pixels,0,WINDOW_WIDTH*WINDOW_HEIGHT*sizeof(Pixel));
#else
    slots[0]={WINDOW_WIDTH,WINDOW_HEIGHT,(Pixel*)calloc(WINDOW_WIDTH*WINDOW_HEIGHT,sizeof(Pixel))};
#endif
    set_offset(0,0);set_view(0,0,WINDOW_WIDTH,WINDOW_HEIGHT);disable_scissor();enable_blend();
}
void Render::set_view(int x,int y,int w,int h){view[0]=x;view[1]=y;view[2]=w;view[3]=h;}
void Render::set_offset(int x,int y){offset[0]=x;offset[1]=y;}
void Render::enable_scissor(int x,int y,int w,int h){
    clipped=true;clip[0]=x;clip[1]=y;clip[2]=x+w;clip[3]=y+h;
}
void Render::disable_scissor(){clipped=false;}
void Render::enable_blend(){blend=true;}
void Render::disable_blend(){blend=false;}
void Render::clear(Color c){
    Surface &s=target();if(s.pixels)std::fill_n(s.pixels,s.w*s.h,rgba(c));
}
unsigned psp_take_pixels(void *pixels,int w,int h,PspAlpha alpha){
    if(!pixels||w<1||h<1||w>2048||h>2048||w*h>1048576)return 0;
    auto *p=static_cast<Pixel*>(pixels);
    for(int i=0;i<4095;++i){
        unsigned id=hint;hint=hint==4095?1:hint+1;
#ifdef ESA_PCM_BANK
        if(id==4095)continue;
#endif
        if(slots[id].pixels)continue;
        slots[id]={w,h,p,alpha};return id;
    }
    return 0;
}
#ifdef ESA_PCM_BANK
unsigned esa_room::bind_tiles(void *pixels,int w,int h){
    // This slot always points to the same static array, never heap storage.
    // Different tilesets need different transparency classifications.
    constexpr unsigned id=4095;
    free(tile_alpha[id]);
    tile_alpha[id]=nullptr;
    slots[id]={w,h,static_cast<Pixel*>(pixels),PSP_BINARY};
    linear_filter[id]=false;
    return id;
}
#endif
Texture Render::create_tex(void *pixels,Format f,int w,int h){
    if(w<1||h<1||w>2048||h>2048||w*h>1048576)return 0;
    Pixel *p=(Pixel*)malloc(4*w*h);if(!p)return 0;
    if(!pixels)memset(p,0,4*w*h);
    else if(f==RGBA)memcpy(p,pixels,4*w*h);
    else for(int j=0;j<w*h;++j)p[j]=0xffffffu|(Pixel(((unsigned char*)pixels)[j])<<24);
    unsigned id=psp_take_pixels(p,w,h);
    if(!id)free(p);
    return id;
}
void Render::delete_tex(Texture id){
#ifdef ESA_PCM_BANK
    if(id==4095)return;
#endif
    if(id&&id<4096){free(tile_alpha[id]);tile_alpha[id]=nullptr;}
    if(id&&id<4096){if(scratch==id)scratch=0;linear_filter[id]=false;free(slots[id].pixels);slots[id]={};hint=id;}
}
void Render::draw_quad(int x,int y,int r,int b,Color c){
    rect(x,y,r,b,rgba(c),rgba(c),false,nullptr,0,0,0,0);
}
void Render::draw_horizontal_gradient(int x,int y,int r,int b,Color c,Color d){
    rect(x,y,r,b,rgba(c),rgba(d),false,nullptr,0,0,0,0);
}
void Render::draw_vertical_gradient(int x,int y,int r,int b,Color c,Color d){
    rect(x,y,r,b,rgba(c),rgba(d),true,nullptr,0,0,0,0);
}
#include "tile_blit.inc"
bool psp_blit_region(unsigned t,int x,int y,int sx,int sy,int w,int h){
    if(effect!=Render::NONE||!t||t>=4096||!slots[t].pixels)return false;
    auto &dst=target();
    const auto &s=slots[t];
    if(s.pixels==dst.pixels||!dst.pixels||sx<0||sy<0||w<=0||h<=0||sx>s.w-w||sy>s.h-h)return false;
    x+=Render::offset[0]+view[0];y+=Render::offset[1]+view[1];
    int l=std::max(0,x),r=std::min(dst.w,x+w),top=std::max(0,y),b=std::min(dst.h,y+h);
    if(clipped){
        l=std::max(l,clip[0]);r=std::min(r,clip[2]);
        top=std::max(top,clip[1]);b=std::min(b,clip[3]);
    }
    if(l<r&&top<b)blit(s,dst,l,top,l-x+sx,top-y+sy,r-l,b-top);
    return true;
}
void Render::draw_tex(int x,int y,int r,int b,Color c,Texture t){
    if(t<4096 && r-x==slots[t].w && b-y==slots[t].h && rgba(c)==0xffffffffu &&
       psp_blit_region(t,x,y,0,0,r-x,b-y))return;
    draw_tex(x,y,r,b,c,t,0,0,1,1);
}
void Render::draw_tex(int x,int y,int r,int b,Color c,Texture t,float u,float v,float u2,float v2){
    if(t&&t<4096&&slots[t].pixels)rect(x,y,r,b,rgba(c),0,false,&slots[t],u,v,u2,v2);
}
Framebuffer::~Framebuffer(){unbind();Render::delete_tex(tex);}
void Framebuffer::init(int w,int h){
    unbind();Render::delete_tex(tex);tex=Render::create_tex(nullptr,Render::RGBA,w,h);
}
void Framebuffer::bind(){
    if(!tex)return;
    for(auto *it=current_fbo;it;it=it->old_fbo)if(it==this)return;
    old_fbo=current_fbo;current_fbo=this;
}
void Framebuffer::unbind(){
    auto **it=&current_fbo;
    while(*it&&*it!=this)it=&(*it)->old_fbo;
    if(*it)*it=old_fbo;
    old_fbo=nullptr;
}
bool psp_present(Pixel *dst){
    bool scaled=false;
#if defined(ESA_PSP_KEYS) && defined(__PSP__)
    if(slots[0].pixels && slots[0].w==160 && slots[0].h==128)
        scaled=begin_scale(slots[0].pixels,dst,esa::psp_session().displayed().get(0));
    // While GE reads the finished canvas, the CPU only touches audio data.
    unsigned start=sceKernelGetSystemTimeLow();
    ChowdrenAudio::pump_audio();
    esa_perf::audio(sceKernelGetSystemTimeLow()-start);
    if(scaled)end_scale();
#elif defined(__PSP__)
    ChowdrenAudio::pump_audio();
#endif
    return scaled || esa::psp_session().displayed().present(slots[0].pixels,slots[0].w,slots[0].h,dst);
}
void Render::set_filter(Texture t,bool linear){
    if(t&&t<4096&&slots[t].pixels)linear_filter[t]=linear;
}
Texture Render::copy_rect(int x,int y,int r,int b){
    const Surface &src=target();
    if(!src.pixels||r<=x||b<=y||unsigned(r)-unsigned(x)>2048||unsigned(b)-unsigned(y)>2048)return 0;
    int w=r-x,h=b-y;
    if(!scratch||slots[scratch].w!=w||slots[scratch].h!=h){
        delete_tex(scratch);
        scratch=create_tex(nullptr,RGBA,w,h);
        if(!scratch)return 0;
    }
    Pixel *out=slots[scratch].pixels;
    std::fill_n(out,w*h,0u);
    const int left=std::max(0,x),right=std::min(src.w,r);
    // Chowdren samples the temporary capture with inverted V coordinates.
    if(left<right)for(int j=std::max(0,y);j<std::min(src.h,b);++j)
        memcpy(out+(b-1-j)*w+(left-x),src.pixels+j*src.w+left,(right-left)*sizeof(Pixel));
    return scratch;
}
namespace {
struct Vertex {float x,y,u,v;};
float edge(const Vertex &a,const Vertex &b,float x,float y){
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}
bool covers(float d,const Vertex &a,const Vertex &b){
    return d>0||(d==0&&(a.y>b.y||(a.y==b.y&&a.x<b.x)));
}
void triangle(Vertex a,Vertex b,Vertex c,Pixel tint,const Surface *s){
    float area=edge(a,b,c.x,c.y);
    if(!std::isfinite(area)||area==0)return;
    if(area<0){std::swap(b,c);area=-area;}
    float left=std::max(0.f,std::min({a.x,b.x,c.x}));
    float top=std::max(0.f,std::min({a.y,b.y,c.y}));
    float right=std::min(float(target().w),std::max({a.x,b.x,c.x}));
    float bottom=std::min(float(target().h),std::max({a.y,b.y,c.y}));
    if(left>=right||top>=bottom)return;
    for(int y=int(top);y<bottom;y++)for(int x=int(left);x<right;x++){
        float i=edge(b,c,x+.5f,y+.5f),j=edge(c,a,x+.5f,y+.5f),k=edge(a,b,x+.5f,y+.5f);
        if(!covers(i,b,c)||!covers(j,c,a)||!covers(k,a,b))continue;
        if(!s){put(x,y,tint);continue;}
        float u=(i*a.u+j*b.u+k*c.u)/area,v=(i*a.v+j*b.v+k*c.v)/area;
        put(x,y,sample(*s,u*s->w,v*s->h,tint));
    }
}
void quad(float *p,Color c,const Surface *s){
    Vertex v[4];
    for(int i=0;i<4;i++){
        v[i]={p[2*i]+Render::offset[0]+view[0],p[2*i+1]+Render::offset[1]+view[1],
              float(i==1||i==2),float(i>=2)};
    }
    triangle(v[0],v[1],v[2],rgba(c),s);
    triangle(v[0],v[2],v[3],rgba(c),s);
}
}
void Render::draw_quad(float *p,Color c){quad(p,c,nullptr);}
void Render::draw_tex(float *p,Color c,Texture t){
    if(t&&t<4096&&slots[t].pixels)quad(p,c,&slots[t]);
}

void Render::set_effect(int id){effect=id;}
void Render::set_effect(int id,FrameObject *,int,int){set_effect(id);}
void Render::disable_effect(){effect=Render::NONE;}

// ESA upgrade rays. Traverse the long axis of a rotated strip and sample
// only its occupied source rows. Each index denotes an immutable asset,
// independent of the texture slot assigned after a cache eviction.
#ifdef ESA_PSP_KEYS
bool esa_draw_ray(unsigned tex,unsigned index,int x,int y,int hx,int hy,
                  Color color,float angle,float sx,float sy){
    if(!tex||tex>=4096||index>=12||!blend||linear_filter[tex]||
       effect!=Render::NONE||sx<1||sy>1)return false;
    if(!(sy>0.00001f))return true;
    const Surface &src=slots[tex];
    if(!src.pixels||src.w!=32||src.h!=32)return false;
    struct Rows {int first,end;bool ready;};
    static Rows bounds[12]={};
    Rows &rows=bounds[index];
    if(!rows.ready){
        rows.first=32;
        for(int i=0;i<1024;i++)if(src.pixels[i]>>24){
            rows.first=std::min(rows.first,i/32);
            rows.end=i/32+1;
        }
        rows.ready=true;
    }
    if(rows.first>=rows.end)return true;
    const float c=cosf(angle),s=sinf(angle);
    const bool vertical=fabsf(s)>fabsf(c);
    // Unit vectors along the sprite's U and V in major/minor coordinates.
    const float a=vertical?-s:c,b=vertical?c:-s;
    const float d=vertical?c:s,e=vertical?s:c;
    x+=Render::offset[0]+view[0];y+=Render::offset[1]+view[1];
    const int origin=vertical?y:x,base=vertical?x:y;
    const int width=vertical?target().h:target().w,height=vertical?target().w:target().h;
    const float lo=(rows.first-hy)*sy,hi=(rows.end-hy)*sy;
    const float u0=-hx*sx*a,u1=(32-hx)*sx*a;
    int first=std::max(0,origin+int(std::min(u0,u1)+std::min(lo*d,hi*d))-1);
    int last=std::min(width,origin+int(std::max(u0,u1)+std::max(lo*d,hi*d))+2);
    const float inv=1/e,step=-d*inv,invX=1/sx,invY=1/sy;
    const float low=base+std::min(lo*inv,hi*inv),high=base+std::max(lo*inv,hi*inv);
    const Pixel tint=rgba(color);
    for(int i=first;i<last;i++){
        float m=i+.5f-origin;
        int from=std::max(0,int(low+m*step+.5f)-1);
        int to=std::min(height,int(high+m*step+.5f)+1);
        for(int j=from;j<to;j++){
            float n=j+.5f-base;
            float v=hy+(d*m+e*n)*invY;
            if(v<rows.first||v>=rows.end)continue;
            float u=hx+(a*m+b*n)*invX;
            if(u<0||u>=32)continue;
            Pixel p=src.pixels[int(v)*32+int(u)];
            if(!(p>>24))continue;
            if(tint!=0xffffffffu)p=sample(src,u,v,tint);
            put(vertical?j:i,vertical?i:j,p);
        }
    }
    return true;
}
#endif
