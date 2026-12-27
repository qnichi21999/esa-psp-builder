#ifndef ESA_TILEMAP_VIEW_H
#define ESA_TILEMAP_VIEW_H
#include "tilemap.h"

namespace esa {

struct TileRect {
    int left, top, right, bottom;
    TileRect(int l=0,int t=0,int r=0,int b=0) : left(l),top(t),right(r),bottom(b) {}
};

// Test a tileset pixel for nonzero opacity. The backend handles RGBA/colour-key
// storage; callers must never read outside the supplied tileset dimensions.
typedef bool (*TilePixelTest)(void *image,int x,int y);

struct TileRenderSettings {
    Tile tile;
    int offset_x,offset_y;
    unsigned tileset;
    std::uint32_t tint;
    float opacity;
    bool visible;
    explicit TileRenderSettings(Tile value,unsigned set) : tile(value),offset_x(0),offset_y(0),
        tileset(set),tint(0xffffff),opacity(1.0f),visible(true) {}
};
struct TileDrawCommand {
    void *image;
    int x,y,source_x,source_y,width,height;
    std::uint32_t tint;
    float opacity;
};
struct TileGrid {
    const Tile *tiles;
    int pitch, cols, rows;
    int x,y;
    TileRect clip;
    bool clipped;
};
class TileMapView;
class TileRenderSink {
public:
    virtual ~TileRenderSink() {}
    virtual void on_layer(TileMapView &view,int index)=0;
    virtual void on_tile(TileMapView &view,TileRenderSettings &settings)=0;
    virtual void draw_tile(const TileDrawCommand &command)=0;
    // Optional fast path for an unmodified non-wrapping 8x8 layer.
    virtual bool draw_grid(const Tileset &,const TileGrid &) { return false; }
};

// ESA uses zoom=1 and no overlap filters, animation definitions or sub-layer
// render links. Those unused extension features are deliberately not exposed.
class TileMapView {
    const Tileset *collision_tileset(const TileLayer &layer) const;
    bool opaque(const Tileset &set,int x,int y,TilePixelTest test) const;
public:
    TileMap *map;
    int x,y,width,height;
    int camera_x,camera_y;
    bool outside_collision,fine_collision;
    bool tile_callbacks,layer_callbacks,accurate_clip;
    int min_layer,max_layer;
    int callback_layer,callback_x,callback_y;
    TileRect margin;
    TileMapView();
    int layer_x(const TileLayer &layer) const;
    int layer_y(const TileLayer &layer) const;
    bool point_solid(int px,int py,int layer_index,TilePixelTest test) const;
    bool overlaps(const TileRect &rect,int layer_index,TilePixelTest test) const;
    bool collision_ready(int layer_index) const;
    void render(TileRenderSink &sink,int skip_x=0,int skip_y=0);
};

} // namespace esa
#endif
