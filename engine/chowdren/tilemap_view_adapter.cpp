#include "tilemap_view_adapter.h"
#include "tilemap_adapter.h"
#include "collision.h"
#include "image.h"
#ifdef ESA_PSP_KEYS
#include "render.h"
#include "tile_blit.h"
#endif
#include <algorithm>

namespace {
bool image_pixel(void *resource,int x,int y) {
    Image *image=static_cast<Image*>(resource);
    image->load();
    if (x<0 || y<0 || x>=image->width || y>=image->height) return false;
    if (!image->image && !image->alpha.data) return false;
    return image->get_alpha(x,y);
}
}

TileMapViewObject::TileMapViewObject(int x,int y,int type_id)
    : FrameObject(x,y,type_id),active_tile(0),parent_map(0),auto_scroll(false),
      transparent(true),background(0) {
    collision=new InstanceBox(this);
}
TileMapViewObject::~TileMapViewObject() { attach(0); delete collision; }
void TileMapViewObject::attach(TileMapObject *map) {
    if (parent_map==map) return;
    if (parent_map) {
        std::vector<TileMapViewObject*> &views=parent_map->views;
        views.erase(std::remove(views.begin(),views.end(),this),views.end());
    }
    parent_map=map;
    view.map=map ? &map->map : 0;
    if (map) map->views.push_back(this);
}
void TileMapViewObject::sync_view() {
    view.x=get_x(); view.y=get_y(); view.width=width; view.height=height;
    if (auto_scroll) { view.camera_x=frame->off_x; view.camera_y=frame->off_y; }
}
void TileMapViewObject::update() { sync_view(); }
void TileMapViewObject::call_tile() {}
void TileMapViewObject::call_layer() {}
void TileMapViewObject::on_layer(esa::TileMapView &,int) { call_layer(); }
void TileMapViewObject::on_tile(esa::TileMapView &,esa::TileRenderSettings &settings) {
    active_tile=&settings;
    call_tile();
    active_tile=0;
}
bool TileMapViewObject::draw_grid(const esa::Tileset &set,const esa::TileGrid &grid){
#ifdef ESA_PSP_KEYS
    if((blend_color.r&blend_color.g&blend_color.b&blend_color.a)!=255)return false;
    Image *image=static_cast<Image*>(set.image);
    if(!image->tex)image->upload_texture();
    return psp_blit_grid(image->tex,set,grid,-layer->off_x,-layer->off_y);
#else
    return false;
#endif
}
void TileMapViewObject::draw_tile(const esa::TileDrawCommand &command) {
    Color color(int(command.tint));
    color.a=static_cast<unsigned char>(std::max(0.0f,std::min(255.0f,command.opacity*255.0f)));
    color.r=int(color.r)*blend_color.r/255;
    color.g=int(color.g)*blend_color.g/255;
    color.b=int(color.b)*blend_color.b/255;
    color.a=int(color.a)*blend_color.a/255;
    static_cast<Image*>(command.image)->draw(command.x-layer->off_x,command.y-layer->off_y,
        command.source_x,command.source_y,command.width,command.height,color);
}
void TileMapViewObject::draw() {
    int skip_x=0,skip_y=0;
    sync_view();
    if (!view.map) return;
    begin_draw();
    if (!transparent) Render::draw_quad(x,y,x+width,y+height,Color(int(background)));
#ifdef ESA_PSP_KEYS
    // Draw commands are in world coordinates. Clip the render pass only;
    // collision queries and layer origins must retain the whole room.
    const int full_w=view.width,full_h=view.height;
    if(!view.tile_callbacks && !view.layer_callbacks){
        skip_x=layer->off_x-Render::offset[0]-view.x;
        skip_y=layer->off_y-Render::offset[1]-view.y;
        view.width=std::min(full_w,layer->off_x-Render::offset[0]+WINDOW_WIDTH-view.x);
        view.height=std::min(full_h,layer->off_y-Render::offset[1]+WINDOW_HEIGHT-view.y);
    }
#endif
    view.render(*this,skip_x,skip_y);
#ifdef ESA_PSP_KEYS
    view.width=full_w;view.height=full_h;
#endif
    end_draw();
}
bool TileMapViewObject::collision_ready(int index) {
    sync_view(); return view.collision_ready(index);
}
bool TileMapViewObject::overlaps_object(FrameObject *object,int index) {
    if (!object) return false;
    sync_view();
    esa::TileRect rect(object->get_box_index(0),object->get_box_index(1),
        object->get_box_index(2),object->get_box_index(3));
    return view.overlaps(rect,index,image_pixel);
}
bool TileMapViewObject::point_solid(int x,int y,int index) {
    sync_view(); return view.point_solid(x,y,index,image_pixel);
}
void TileMapViewObject::tile_offset(int x,int y) {
    if (active_tile) { active_tile->offset_x=x; active_tile->offset_y=y; }
}
void TileMapViewObject::tile_value(int x,int y) {
    if (active_tile) active_tile->tile=esa::Tile(x,y);
}
void TileMapViewObject::tile_tint(unsigned tint) {
    if (active_tile) active_tile->tint=tint;
}
