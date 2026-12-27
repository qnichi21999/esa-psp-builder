#include "psp_session.h"
namespace esa {
PspSession &psp_session(){
    static PspSession session;
    return session;
}
}
