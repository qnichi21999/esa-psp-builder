#include "tilemap_adapter.h"
#include "objects/surface.h"
#include "tilemap_view_adapter.h"

TileMapObject::TileMapObject(int x, int y, int type_id) : FrameObject(x, y, type_id), map(8,8) {}
TileMapObject::~TileMapObject() {
    while (!views.empty()) views.back()->attach(0);
}
void TileMapObject::attach_viewport(TileMapViewObject *viewport) {
    if (viewport) viewport->attach(this);
}
void TileMapObject::set_tile(int x, int y, int tx, int ty) {
    if (map.current_layer()) map.current_layer()->set(x,y,tx,ty);
}
void TileMapObject::select_layer(int index) { map.select_layer(index); }
void TileMapObject::clear_tile(int x, int y) {
    if (map.current_layer()) map.current_layer()->clear(x,y);
}
void TileMapObject::fill_area(int l, int t, int r, int b, int tx, int ty) {
    if (map.current_layer()) map.current_layer()->fill(l,t,r,b,tx,ty);
}
void TileMapObject::add_surface_tilesets(SurfaceObject *source) {
    if (!source) return;
    std::vector<esa::Tileset> images;
    for (std::size_t i=0; i<source->images.size(); ++i) {
        SurfaceImage& surface=source->images[i];
        images.push_back(esa::Tileset(surface.handle,
            surface.get_display_width(),surface.get_display_height()));
    }
    map.add_tilesets(images);
}
void TileMapObject::add_layer(int width, int height) { map.add_layer(width,height); }
void TileMapObject::clear_tilesets() { map.clear_tilesets(); }
void TileMapObject::clear_layer() { if (map.current_layer()) map.current_layer()->clear(); }
void TileMapObject::set_sublayer_value(int sub, int x, int y, int value) {
    esa::TileLayer *layer=map.current_layer();
    if (layer && sub>=0 && static_cast<std::size_t>(sub)<layer->sublayers.size())
        layer->sublayers[sub].set(x,y,static_cast<std::uint32_t>(value));
}
void TileMapObject::add_medium_sublayer() {
    if (map.current_layer()) map.current_layer()->add_sublayer(2,0);
}
int TileMapObject::tileset_width(int index) const { return map.tileset_width(index); }
int TileMapObject::tileset_height(int index) const { return map.tileset_height(index); }
int TileMapObject::layer_width(int index) const { return map.layer_width(index); }
int TileMapObject::layer_tileset_x(int index,int x,int y) const { return map.layer_tileset_x(index,x,y); }
int TileMapObject::layer_count() const { return static_cast<int>(map.layer_count()); }
int TileMapObject::sublayer_int(int index,int sub,int x,int y) const { return map.sublayer_int(index,sub,x,y); }
