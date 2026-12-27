#pragma once
#include "psp_session.h"
#include "render.h"
#include <string>

namespace esa {
inline void handheld_icon(int x,int y){
    const Color bezel(85,104,155),blue(110,185,219),dark(13,20,40),ink(207,227,255);
    auto box=[=](int l,int t,int r,int b,Color c){Render::draw_quad(x+l,y+t,x+r,y+b,c);};
    box(1,0,15,8,bezel);box(0,1,16,7,bezel);box(4,1,12,7,dark);
    box(5,2,11,6,blue);box(5,2,8,3,ink);
    box(1,3,4,4,ink);box(2,2,3,5,ink);
    box(12,4,13,5,ink);box(14,2,15,3,ink);
}
// Indices are the actions in Fusion's controls array. PSP bindings are
// independent of the legacy keyboard and WinMM entries in ESA_Settings.
inline int hint_button(unsigned action){
    using P=PspOptions;
    static const int binding[]={P::Bind2,P::Bind1,P::Bind5,P::Bind4,P::Bind3,-1,P::Bind6};
    if(action<4 || action>10 || action==9)return 0;
    return psp_session().displayed().get(binding[action-4]);
}
inline std::string button_hint(unsigned action){
    static const char *arrows[]={"right","left","up","down"};
    static const char *buttons[]={"cross","square","circle","r","triangle","select"};
    return action<4?arrows[action]:buttons[hint_button(action)];
}
// Logical pixels, so the glyphs keep their shape at all three output scales.
inline void button_icon(int x,int y,int button,Color color){
    static const unsigned char glyphs[][5]={
        {17,10,4,10,17}, {31,17,17,17,31}, {14,17,17,17,14},
        {30,17,30,18,17}, {4,10,10,17,31}, {0,0,31,31,0}
    };
    for(int row=0;row<5;++row){
        unsigned bits=glyphs[button][row];
        for(int i=0;i<5;++i){
            if(!(bits&(16>>i)))continue;
            int first=i;
            while(i<4 && (bits&(8>>i)))++i;
            Render::draw_quad(x+first,y+row,x+i+1,y+row+1,color);
        }
    }
}
inline void interaction_hint(int x,int y,unsigned opacity){
    // Use the Select label when the user binds interact to the left oval.
    int button=hint_button(8);
    int w=button==5?7:4;
    Render::draw_quad(x-w,y-1,x+w+1,y+8,Color(10,14,30,opacity));
    Render::draw_quad(x-w+1,y,x+w,y+7,Color(45,63,88,opacity));
    Color ink(255,244,198,opacity);
    if(button==5){
        // SEL
        static const int rows[]={0x777,0x444,0x764,0x144,0x777};
        for(int j=0;j<5;++j)for(int i=0;i<11;++i)
            if(rows[j]&(1<<(10-i)))Render::draw_quad(x+i-5,y+j+1,x+i-4,y+j+2,ink);
    }else button_icon(x-2,y+1,button,ink);
}
}
