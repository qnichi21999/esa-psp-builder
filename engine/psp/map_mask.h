#pragma once
#include <cstdio>
#include "checkpoint.h"
#include <cstring>
namespace {
// ESA owns one map surface with two zoom levels. Each pixel is hidden until
// the game punches a keyed black rectangle through the opaque background.
struct MapMask {
    unsigned char bits[201][33];
    int w,h;
    void reset(int zoom){
        w=1+(128<<zoom);h=1+(100<<zoom);
        memset(bits,0,sizeof bits);
    }
    void reveal(int x,int y,int width,int height){
        for(int j=std::max(0,y);j<h && j<y+height;j++)
            for(int i=std::max(0,x);i<w && i<x+width;i++)
                bits[j][i/8]|=1u<<(i%8);
    }
    void draw(int x,int y,Color color){
        for(int j=0;j<h;j++){
            if(y+j+Render::offset[1]<0 || y+j+Render::offset[1]>=WINDOW_HEIGHT)continue;
            int start=0;
            for(int i=0;i<w;i++){
                if(!(bits[j][i/8]&(1u<<(i%8))))continue;
                if(i>start)Render::draw_quad(x+start,y+j,x+i,y+j+1,color);
                start=i+1;
            }
            if(start<w)Render::draw_quad(x+start,y+j,x+w,y+j+1,color);
        }
    }
    bool transfer(const std::string &filename,bool write){
        std::string path=convert_path(filename);
        if(path.empty())return false;
        path+=".mask";
        if(write){
            // A station writes both zoom levels even without exploration.
            // Compare the actual slot file, including its length, so new,
            // truncated and switched slots never inherit another slot's map.
            FILE *existing=std::fopen(path.c_str(),"rb");
            if(existing){
                unsigned char saved[sizeof bits];
                bool same=std::fread(saved,1,sizeof saved,existing)==sizeof saved &&
                    std::fgetc(existing)==EOF && !std::ferror(existing) &&
                    std::memcmp(saved,bits,sizeof bits)==0;
                if(std::fclose(existing)==0 && same)return true;
            }
            return esa_checkpoint::write(path,bits,sizeof bits);
        }
        esa_checkpoint::recover(path);
        FILE *f=fopen(path.c_str(),"rb");
        if(!f)return false;
        bool ok=fread(bits,sizeof bits,1,f)==1;
        return fclose(f)==0 && ok;
    }
};
MapMask fog[2];
}

// Station markers use 4-pixel cells on the small map. Shared borders can
// be uncovered by an adjacent room, so test the interior of the cell.
bool esa_station_revealed(int col,int row){
    const MapMask &map=fog[0];
    if(col<0 || row<0 || col>=32 || row>=25)return false;
    const int x=4*col+2,y=4*row+2;
    return x<map.w && y<map.h && (map.bits[y][x/8]&(1u<<(x%8)));
}
