#pragma once
#include "render.h"
class Framebuffer {
public:
    Texture tex=0;
    Framebuffer *old_fbo=nullptr;
    Framebuffer()=default;
    Framebuffer(int w,int h){init(w,h);}
    Framebuffer(const Framebuffer&)=delete;
    Framebuffer& operator=(const Framebuffer&)=delete;
    ~Framebuffer();
    void init(int w,int h);
    void bind();
    void unbind();
    Texture get_tex(){return tex;}
};
extern Framebuffer *current_fbo;
