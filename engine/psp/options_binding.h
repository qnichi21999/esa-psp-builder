#pragma once
#include "psp_session.h"
class GlobalValues;
class GlobalStrings;

namespace esa {
struct OptionRow {
    int cursor, key, title_slot, value_slot;
    const char *title;
};
struct OptionsBinding {
    int frame, page_slot, page, cursor_slot, action_slot, result_slot;
    const OptionRow *rows;
    unsigned count;
};
class OptionsEvents {
    bool active=false;
    bool finished=false;
    void publish(const OptionsBinding &,GlobalStrings &,const PspOptions &);
public:
    enum Action { Idle, Previous, Next, Save, Cancel, Defaults };
    enum Result { Pending, Saved, Cancelled, SaveFailed };
    void update(const OptionsBinding &,PspSession &,int,GlobalValues &,GlobalStrings &);
    void leave(PspSession &);
};
}
