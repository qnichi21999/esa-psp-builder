#pragma once
#include <string>

namespace esa_room {
struct Entry {
    const char *name;
    unsigned offset, size, w, h, depth; // depth == 0 denotes an RGBA tileset
};
const Entry *find(const std::string &filename);
unsigned room_capacity();
bool unpack(const Entry &entry, void *target);
unsigned bind_tiles(void *pixels, int width, int height);
}
