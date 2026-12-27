"""Start the real-hardware performance logger in the compiled PSP build."""
def instrument(src,out,size):
    body=src.read_text()
    def replace(anchor,value):
        nonlocal body
        if body.count(anchor)!=1:raise ValueError('Runtime changed: '+anchor)
        body=body.replace(anchor,value,1)
    replace('    install_crash_handler();','''    if(argc && argv && argv[0]){
        std::string path(argv[0]);
        size_t slash=path.find_last_of('/');
        if(slash!=std::string::npos)chdir(path.substr(0,slash).c_str());
    }
    struct stat assets;
    if(stat("Assets.dat",&assets)!=0 || assets.st_size!=%d){
        boot_log("ESA PSP: missing or incomplete Assets.dat");
        return 1;
    }
    boot_log("ESA PSP | target 55 Hz | packed rooms | Assets.dat OK");
    install_crash_handler();'''%size)
    replace('bool GameManager::update()\n{','bool GameManager::update()\n{\n    esa_perf::begin();')
    replace('    platform_begin_draw();\n    PROFILE_END();','''    auto *hero=frame->index==2?frame->instances.items[80].back_obj:nullptr;
    esa_perf::draw_start(frame->index,
        frame->index==2?int(frame->global_values->get(0)):0,
        frame->index==2?int(frame->global_values->get(1)):0,
        hero?hero->get_x():-1,hero?hero->get_y():-1);
    platform_begin_draw();
    PROFILE_END();''')
    replace('    frame->data->on_app_end();','    esa_perf::complete();\n    frame->data->on_app_end();')
    body=r'''#include "chowconfig.h"
#include "esa_perf.h"
#include <cstdio>
#include <string>
#include <unistd.h>
#include <sys/stat.h>
static void boot_log(const char *msg){
    FILE *f=fopen("ESA_BOOT.TXT","a");
    if(f){fprintf(f,"%s\n",msg);fclose(f);}
}
'''+body
    path=out/'esa_run.cpp'
    if not path.exists() or path.read_text()!=body:path.write_text(body)
    return path
