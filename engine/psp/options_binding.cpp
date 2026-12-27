#include "options_binding.h"
#include "globals.h"

namespace esa {
void OptionsEvents::publish(const OptionsBinding &b,GlobalStrings &text,const PspOptions &options){
    for(unsigned i=0;i<b.count;++i){
        const auto &r=b.rows[i];
        text.set(r.title_slot,r.title);
        text.set(r.value_slot,options.label(r.key));
    }
}
void OptionsEvents::leave(PspSession &s){
    if(active)s.cancel();
    active=finished=false;
}
void OptionsEvents::update(const OptionsBinding &b,PspSession &s,int frame,
                           GlobalValues &values,GlobalStrings &text){
    if(frame!=b.frame||values.get_int(b.page_slot)!=b.page){
        leave(s);
        return;
    }
    if(finished)return;
    if(!active){
        s.begin();
        active=true;
        values.set(b.result_slot,Pending);
    }
    int action=values.get_int(b.action_slot);
    bool consume=false;
    if(action==Previous||action==Next){
        // The command slot is dedicated to PSP. Drop navigation pulses on
        // unrelated rows so they cannot replay after the cursor moves.
        consume=true;
        int cursor=values.get_int(b.cursor_slot);
        for(unsigned i=0;i<b.count;++i){
            const auto &r=b.rows[i];
            if(r.cursor!=cursor)continue;
            int n=PspOptions::choices(r.key);
            int next=(s.displayed().get(r.key)+n+(action==Next?1:-1))%n;
            consume=s.set(r.key,next);
            break;
        }
    }else if(action==Defaults){
        s.defaults();consume=true;
    }else if(action==Save||action==Cancel){
        consume=true;
        if(action==Save&&!s.commit()){
            values.set(b.result_slot,SaveFailed);
        }else{
            if(action==Cancel)s.cancel();
            active=false;finished=true;
            values.set(b.result_slot,action==Save?Saved:Cancelled);
        }
    }
    if(consume){
        values.set(b.action_slot,Idle);
        if(active&&action!=Save)values.set(b.result_slot,Pending);
    }
    publish(b,text,s.displayed());
}
}
