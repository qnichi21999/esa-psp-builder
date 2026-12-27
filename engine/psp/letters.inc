// Included by pad.cpp. Letters are consumed by the puzzle events only, so
// selecting C or S cannot also fire a shot or open the map.
#include "esa/letters.h"
#include "render.h"
namespace esa {
namespace {
bool typing=false;
int cursor=0,letter=0;
unsigned previousPad=0;
char history[8]={};
const unsigned char font[][5]={
 {14,17,31,17,17},{30,17,30,17,30},{15,16,16,16,15},{30,17,17,17,30},
 {31,16,30,16,31},{31,16,30,16,16},{15,16,19,17,15},{17,17,31,17,17},
 {14,4,4,4,14},{7,2,2,18,12},{17,18,28,18,17},{16,16,16,16,31},
 {17,27,21,17,17},{17,25,21,19,17},{14,17,17,17,14},{30,17,30,16,16},
 {14,17,17,19,15},{30,17,30,18,17},{15,16,14,1,30},{31,4,4,4,4},
 {17,17,17,17,14},{17,17,17,10,4},{17,17,21,27,17},{17,10,4,10,17},
 {17,10,4,4,4},{31,2,4,8,31}
};
void glyph(int x,int y,int i,Color color){
    for(int r=0;r<5;r++)for(int c=0;c<5;c++)
        if(font[i][r]&(16>>c))Render::draw_quad(x+c,y+r,x+c+1,y+r+1,color);
}
}
int puzzle_letter(){return letter;}
bool read_letters(unsigned raw,bool enabled){
    const unsigned chord=PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER;
    const unsigned pressed=raw&~previousPad;
    previousPad=raw;
    letter=0;
    if(!enabled || (raw&chord)!=chord){
        typing=false;
        return false;
    }
    if(!typing){
        cursor=0;
        for(char &c:history)c=0;
        typing=true;
    }
    if(pressed&(PSP_CTRL_UP|PSP_CTRL_DOWN))cursor=(cursor+13)%26;
    if(pressed&PSP_CTRL_LEFT)cursor=cursor/13*13+(cursor+12)%13;
    if(pressed&PSP_CTRL_RIGHT)cursor=cursor/13*13+(cursor+1)%13;
    if(pressed&PSP_CTRL_CROSS){
        letter='A'+cursor;
        for(int i=1;i<8;i++)history[i-1]=history[i];
        history[7]=char(letter);
    }
    return true;
}
void draw_letters(){
    if(!typing)return;
    Render::set_offset(0,0);
    Render::disable_scissor();
    Render::disable_effect();
    Render::enable_blend();
    const Color blue(92,162,210),ink(232,246,255),dark(9,14,31),gold(255,209,111);
    Render::draw_quad(11,5,149,37,blue);
    Render::draw_quad(12,6,148,36,dark);
    for(int i=0;i<26;i++){
        int x=17+(i%13)*10,y=9+(i/13)*9;
        if(i==cursor)Render::draw_quad(x-2,y-1,x+7,y+6,gold);
        glyph(x,y,i,i==cursor?dark:ink);
    }
    for(int i=0;i<8;i++){
        int x=49+i*8;
        if(history[i])glyph(x,28,history[i]-'A',gold);
        else Render::draw_quad(x,32,x+5,33,blue);
    }
}
}
