#pragma once
#include "psp_options.h"

namespace esa {
// The game owns page navigation. Changes affect gameplay only on commit.
class PspSession {
    PspOptions live_, edit_;
    bool editing_;
    unsigned suppress_,last_;
public:
    PspSession():editing_(false),suppress_(0),last_(0){live_.load();}
    void begin(){edit_=live_;editing_=true;}
    bool set(int key,int value){return editing_ && edit_.set(key,value);}
    void defaults(){if(editing_)edit_=PspOptions();}
    void cancel(){editing_=false;}
    bool commit(){
        if(!editing_ || !edit_.save())return false;
        live_=edit_;editing_=false;
        // Don't convert the confirmation press into a gameplay action.
        suppress_=last_ & 0xf301u;
        return true;
    }
    const PspOptions &displayed() const {return editing_?edit_:live_;}
    JoystickSample read(unsigned bits,unsigned char x,unsigned char y){
        last_=bits;
        suppress_ &= bits;
        return live_.sample(bits & ~suppress_,x,y);
    }
};
PspSession &psp_session();
}
