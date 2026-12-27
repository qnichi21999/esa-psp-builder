#include "platform.h"
#include <sys/stat.h>
#include <dirent.h>
#include <cstdio>
#include <algorithm>

// Only relative paths within the application directory. Reject volume prefixes
// and embedded NULs before passing any name to newlib.
std::string convert_path(const std::string &name){
    if(name.empty()||name.find(':')!=name.npos||name.find('\0')!=name.npos)return "";
    std::string path=name;
    std::replace(path.begin(),path.end(),'\\','/');
    if(path.front()=='/')return "";
    std::string result=".";
    size_t i=0;
    while(i<path.size()){
        size_t end=path.find('/',i);
        std::string part=path.substr(i,end-i);
        if(part=="..")return "";
        if(!part.empty()&&part!=".")result+="/"+part;
        if(end==path.npos)break;
        i=end+1;
    }
    return result;
}
static bool info(const std::string &name,struct stat &s){
    std::string path=convert_path(name);
    return !path.empty()&&stat(path.c_str(),&s)==0;
}
size_t platform_get_file_size(const char *name){
    struct stat s;
    return name&&info(name,s)&&S_ISREG(s.st_mode)&&s.st_size>0?size_t(s.st_size):0;
}
bool platform_is_file(const std::string &path){
    struct stat s;return info(path,s)&&S_ISREG(s.st_mode);
}
bool platform_is_directory(const std::string &path){
    struct stat s;return info(path,s)&&S_ISDIR(s.st_mode);
}
bool platform_path_exists(const std::string &path){
    struct stat s;return info(path,s);
}
bool platform_remove_file(const std::string &path){
    return platform_is_file(path)&&std::remove(convert_path(path).c_str())==0;
}
void platform_create_directories(const std::string &name){
    std::string path=convert_path(name);
    if(path.size()<3)return;
    for(size_t i=2;i<=path.size();++i)if(i==path.size()||path[i]=='/'){
        std::string dir=path.substr(0,i);
        if(mkdir(dir.c_str(),0777)!=0&&!platform_is_directory(dir))return;
    }
}
const std::string &platform_get_appdata_dir(){
    static const std::string name="./save/";
    static bool created=false;
    if(!created){
        platform_create_directories(name);
        created=platform_is_directory(name);
    }
    return name;
}
void platform_walk_folder(const std::string &path,FolderCallback &cb){
    const std::string dir=convert_path(path);
    if(dir.empty())return;
    DIR *handle=opendir(dir.c_str());
    if(!handle)return;
    while(auto *entry=readdir(handle)){
        FilesystemItem item;
        item.name=entry->d_name;
        if(item.name=="."||item.name=="..")continue;
        std::string leaf=dir+"/"+item.name;
        if(platform_is_file(leaf))item.flags=FilesystemItem::FILE;
        else if(platform_is_directory(leaf))item.flags=0;
        else continue;
        cb.on_item(item);
    }
    closedir(handle);
}
