#ifndef ESA_CHOWDREN_TILEMAP_ADAPTER_H
#define ESA_CHOWDREN_TILEMAP_ADAPTER_H
#include "frameobject.h"
#include "tilemap.h"

class SurfaceObject;
class TileMapViewObject;

class TileMapObject : public FrameObject {
public:
    FRAMEOBJECT_HEAD(TileMapObject)
    esa::TileMap map;
    std::vector<TileMapViewObject*> views;
    TileMapObject(int x, int y, int type_id);
    ~TileMapObject();
    void attach_viewport(TileMapViewObject *viewport);
    void set_tile(int x, int y, int tile_x, int tile_y);
    void select_layer(int index);
    void clear_tile(int x, int y);
    void fill_area(int left, int top, int right, int bottom, int tile_x, int tile_y);
    void add_surface_tilesets(SurfaceObject *source);
    void add_layer(int width, int height);
    void clear_tilesets();
    void clear_layer();
    void set_sublayer_value(int sublayer, int x, int y, int value);
    void add_medium_sublayer();
    int tileset_width(int index) const;
    int tileset_height(int index) const;
    int layer_width(int index) const;
    int layer_tileset_x(int index, int x, int y) const;
    int layer_count() const;
    int sublayer_int(int index, int sublayer, int x, int y) const;
};

#endif
