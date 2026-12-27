// Compiled with the same stb zlib implementation as the sprite loader.
#include "room_bank.h"
namespace esa_room {
namespace {
#include "esa_room_data.h"
}

unsigned room_capacity() { return maxRoomCells; }

const Entry *find(const std::string &filename) {
    // Match only the ROM data directory. In particular, never intercept saves.
    const char *name = filename.c_str();
    if (name[0]=='.' && (name[1]=='/' || name[1]=='\\')) name+=2;
    if (strncmp(name,"Data",4) || (name[4]!='/' && name[4]!='\\')) return nullptr;
    name+=5;
    unsigned lo=0, hi=sizeof(index)/sizeof(index[0]);
    while(lo<hi) {
        const unsigned mid=lo+(hi-lo)/2;
        const int cmp=strcmp(name,index[mid].name);
        if(!cmp) return &index[mid];
        if(cmp<0) hi=mid; else lo=mid+1;
    }
    return nullptr;
}

bool unpack(const Entry &e, void *target) {
    const int bytes=e.w*e.h*(e.depth?e.depth:1)*4;
    return target && e.offset<=sizeof(packed) && e.size<=sizeof(packed)-e.offset &&
           stbi_zlib_decode_buffer(static_cast<char*>(target),bytes,
                reinterpret_cast<const char*>(packed+e.offset),e.size)==bytes;
}

// All ESA map layers refer to one active tileset. Pixels stay stable for both
// the renderer and image_pixel(), even when the sprite heap is fragmented.
struct RoomImage : Image {
    alignas(64) unsigned pixels[maxTilePixels];
    const Entry *current=nullptr;
    ~RoomImage() {
        // Both the RGBA array and the reserved render slot are non-owning.
        image=nullptr;
        tex=0;
    }
};
static Image *tileset(const Entry &e) {
    static RoomImage atlas;
    if (atlas.current!=&e) {
        atlas.current=nullptr;
        if (e.depth || e.w*e.h>maxTilePixels || !unpack(e,atlas.pixels))
            return nullptr;
        atlas.image=reinterpret_cast<unsigned char*>(atlas.pixels);
        atlas.width=e.w;
        atlas.height=e.h;
        atlas.flags=Image::USED|Image::CACHED|Image::STATIC;
        atlas.tex=bind_tiles(atlas.pixels,e.w,e.h);
        atlas.current=&e;
    }
    return &atlas;
}
}
