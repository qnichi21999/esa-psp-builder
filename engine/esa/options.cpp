#include "events.h"
#include "frame7.h"
#include "objects.h"
#include "collision.h"
#include "media.h"
#include "render.h"
#include "psp_session.h"
#include <pspctrl.h>
#include <cstdio>

namespace {
using Opt=esa::PspOptions;
// Three pixels per glyph plus spacing. Keep the original 160x128 canvas.
void text5(int x,int y,const char *s,Color color){
    static const unsigned short glyph[]={
        025755,065656,034443,065556,074647,074644,034553,055755,072227,
        011152,055655,044447,057755,057775,025552,065644,025573,065655,
        034216,072222,055557,055552,055775,055255,055222,071247,
        075557,026227,061247,061216,055711,074616,034652,071222,025252,025316};
    for(;*s;++s,x+=4){
        int c=*s;
        if(c>='a'&&c<='z')c-=32;
        unsigned v=c>='A'&&c<='Z'?glyph[c-'A']:c>='0'&&c<='9'?glyph[26+c-'0']:
                   c=='%'?051245:c=='-'?000700:c=='>'?042124:c=='<'?012421:0;
        for(int i=0;i<15;++i)if(v&(1u<<(14-i)))
            Render::draw_quad(x+i%3,y+i/3,x+i%3+1,y+i/3+1,color);
    }
}
class Options : public FrameObject {
    InstanceBox bounds{this};
    INI *ini;
    unsigned previous=~0u;
    int row=0,held=0,sound,music,jump;
    bool failed=false;
public:
    Options(INI *file):FrameObject(0,0,MAX_OBJECT_ID-1),ini(file){
        width=160;height=128;collision=&bounds;
        esa::psp_session().begin();
        ini->load_file(platform_get_appdata_dir()+"MMFApplications/ESA_Settings.txt");
        sound=ini->get_value_int("Volume","main",30);
        music=ini->get_value_int("Volume","music",50);
        jump=!!ini->get_value_int("Settings","jhold",0);
    }
    void dealloc() override {delete this;}
    int key(int r)const{return r<6?Opt::Bind1+r:r-6;}
    void draw() override {
        const char *names[]={"Jump","Shoot","Use","Hookshot","Dash","Map","Scale","Input","Deadzone","Sound","Music","Hold jump","Defaults","Save and back"};
        Render::set_offset(0,0);
        for(int i=0;i<14;++i){
            int y=7+8*i;
            if(i==row)Render::draw_quad(6,y-1,154,y+6,Color(111,51,26));
            Color ink=i==row?Color(255,230,136):Color(221,214,188);
            text5(10,y,names[i],ink);
            char buffer[12];
            if(i<9)text5(101,y,esa::psp_session().displayed().label(key(i)),ink);
            else if(i<11){
                std::snprintf(buffer,sizeof buffer,"%d%%",2*(i==9?sound:music));
                text5(101,y,buffer,ink);
            }else if(i==11)text5(101,y,jump?"Yes":"No",ink);
            if(i==row&&i<12){text5(94,y,"<",ink);text5(144,y,">",ink);}
        }
        text5(10,120,failed?"Save failed":"Start save   Circle cancel",Color(255,166,80));
    }
    void step(Frame *owner){
        SceCtrlData pad={};
        if(sceCtrlPeekBufferPositive(&pad,1)<=0)return;
        unsigned b=pad.Buttons,press=b&~previous;
        if(b!=previous||!b)held=0;
        else if(++held>18&&held%4==0)press|=b&0xf0;
        previous=b;
        auto &session=esa::psp_session();
        if(press&PSP_CTRL_CIRCLE){session.cancel();owner->next_frame=1;return;}
        if(press&PSP_CTRL_UP)row=(row+13)%14;
        if(press&PSP_CTRL_DOWN)row=(row+1)%14;
        if((press&PSP_CTRL_START)||(row==13&&(press&PSP_CTRL_CROSS))){
            if(!session.commit()){failed=true;return;}
            ini->set_value_int("Volume","main",sound);
            ini->set_value_int("Volume","music",music);
            ini->set_value_int("Settings","jhold",jump);
            ini->save_file();
            owner->global_values->set(24,music*2);
            owner->global_values->set(26,sound*2);
            media.set_channel_volume(0,music*2);
            owner->next_frame=1;
            return;
        }
        if(row==12&&(press&PSP_CTRL_CROSS)){session.defaults();sound=30;music=50;jump=0;}
        int d=(press&PSP_CTRL_LEFT)?-1:(press&(PSP_CTRL_RIGHT|PSP_CTRL_CROSS))?1:0;
        if(!d)return;
        if(row<9){
            int k=key(row),n=Opt::choices(k);
            session.set(k,(session.displayed().get(k)+n+d)%n);
        }else if(row<11){
            int &v=row==9?sound:music;
            v=std::max(0,std::min(50,v+d));
        }else if(row==11)jump=!jump;
    }
};
}
Frame7::Frame7():FrameData(){name="Frame 7";}
void Frame7::init(){
    ((Frames*)frame)->on_frame_7_init();
    frame->add_object(new Options(static_cast<INI*>(frame->instances.items[Ini_21_type].back_obj)),0);
}
void Frame7::on_end(){esa::psp_session().cancel();((Frames*)frame)->reset();}
void Frame7::event_callback(int){}
void Frame7::handle_events(){static_cast<Options*>(frame->instances.items[MAX_OBJECT_ID-1].back_obj)->step(frame);}
void Frame7::handle_pre_events(){}
void Frame7::on_start(){}
