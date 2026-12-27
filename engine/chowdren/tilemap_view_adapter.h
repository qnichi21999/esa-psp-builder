#ifndef ESA_CHOWDREN_TILEMAP_VIEW_ADAPTER_H
#define ESA_CHOWDREN_TILEMAP_VIEW_ADAPTER_H
#include "frameobject.h"
#include "tilemap_view.h"
class TileMapObject;

class TileMapViewObject : public FrameObject, private esa::TileRenderSink {
    esa::TileRenderSettings *active_tile;
    void sync_view();
    void on_layer(esa::TileMapView &view,int index);
    void on_tile(esa::TileMapView &view,esa::TileRenderSettings &settings);
    void draw_tile(const esa::TileDrawCommand &command);
    bool draw_grid(const esa::Tileset &tileset,const esa::TileGrid &grid) override;
public:
    FRAMEOBJECT_HEAD(TileMapViewObject)
    esa::TileMapView view;
    TileMapObject *parent_map;
    bool auto_scroll,transparent;
    unsigned background;
    TileMapViewObject(int x,int y,int type_id);
    ~TileMapViewObject();
    void attach(TileMapObject *map);
    void update();
    void draw();
    virtual void call_tile();
    virtual void call_layer();
    bool collision_ready(int layer);
    bool overlaps_object(FrameObject *object,int layer);
    bool point_solid(int x,int y,int layer);
    void tile_offset(int x,int y);
    void tile_value(int x,int y);
    void tile_tint(unsigned tint);
};
#endif
