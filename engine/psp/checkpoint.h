#pragma once
#include <cstdio>
#include <string>
#include <cerrno>

namespace esa_checkpoint {
// PSP FAT may reject renaming over an existing entry. In that case keep
// the old file until the new one has closed and acquired its final name.
inline bool recover(const std::string &path){
    FILE *f=std::fopen(path.c_str(),"rb");
    if(f){std::fclose(f);return true;}
    if(errno!=ENOENT)return false;
    const std::string old=path+".previous";
    if(std::rename(old.c_str(),path.c_str())==0)return true;
    return errno==ENOENT;
}
inline bool write(const std::string &path,const void *data,size_t size){
    if(path.empty())return false;
    const std::string tmp=path+".writing",old=path+".previous";
    FILE *f=std::fopen(tmp.c_str(),"wb");
    if(!f)return false;
    bool ok=std::fwrite(data,1,size,f)==size;
    if(std::fclose(f)!=0||!ok){std::remove(tmp.c_str());return false;}
    if(std::rename(tmp.c_str(),path.c_str())==0){
        std::remove(old.c_str());
        return true;
    }
    // Never discard a recovery copy unless the main file is readable.
    f=std::fopen(path.c_str(),"rb");
    if(!f){std::remove(tmp.c_str());return false;}
    std::fclose(f);
    std::remove(old.c_str());
    if(std::rename(path.c_str(),old.c_str())!=0){
        std::remove(tmp.c_str());return false;
    }
    if(std::rename(tmp.c_str(),path.c_str())!=0){
        std::rename(old.c_str(),path.c_str());
        std::remove(tmp.c_str());
        return false;
    }
    std::remove(old.c_str());
    return true;
}
}
