#include "tilemap_view.h"
#include <algorithm>
#include <cmath>

namespace esa {
namespace {
int floor_div(int a,int b) {
    int q=a/b;
    return q-(a%b<0 ? 1 : 0);
}
int positive_mod(int a,int b) { int r=a%b; return r<0 ? r+b : r; }
float layer_position(int offset,int camera,float scroll,bool wrap,int pixels) {
    float p=(offset-camera)*scroll;
    if (wrap && p>0 && pixels>0) p=std::fmod(p,float(pixels));
    return p;
}
}

TileMapView::TileMapView() : map(0),x(0),y(0),width(0),height(0),
    camera_x(0),camera_y(0),outside_collision(false),fine_collision(false),
    tile_callbacks(false),layer_callbacks(false),accurate_clip(false),
    min_layer(0),max_layer(65535),callback_layer(0),callback_x(0),callback_y(0) {}

int TileMapView::layer_x(const TileLayer &layer) const {
    return int(layer_position(layer.settings.offset_x,camera_x,layer.settings.scroll_x,
        layer.settings.wrap_x,int(layer.width())*layer.settings.tile_width)+x);
}
int TileMapView::layer_y(const TileLayer &layer) const {
    return int(layer_position(layer.settings.offset_y,camera_y,layer.settings.scroll_y,
        layer.settings.wrap_y,int(layer.height())*layer.settings.tile_height)+y);
}

const Tileset *TileMapView::collision_tileset(const TileLayer &layer) const {
    unsigned index=layer.settings.collision;
    if (index==255) index=layer.settings.tileset;
    return map->tileset(index);
}

bool TileMapView::opaque(const Tileset &set,int px,int py,TilePixelTest test) const {
    return set.image && test && px>=0 && py>=0 && px<set.width && py<set.height
        && test(set.image,px,py);
}

bool TileMapView::collision_ready(int index) const {
    if (!map) return false;
    const TileLayer *layer=map->layer(index);
    if (!layer || !layer->width() || !layer->height()) return false;
    const Tileset *set=collision_tileset(*layer);
    return set && set->image && layer->settings.tile_width && layer->settings.tile_height;
}

bool TileMapView::point_solid(int px,int py,int layer_index,TilePixelTest test) const {
    if (!map) return false;
    const TileLayer *layer=map->layer(layer_index);
    if (!layer || !layer->width() || !layer->height()) return false;
    const Tileset *set=collision_tileset(*layer);
    if (!set) return false;
    if (!outside_collision && (px<x || py<y || px>x+width || py>y+height)) return false;
    const int tw=layer->settings.tile_width,th=layer->settings.tile_height;
    if (!tw || !th) return false;
    int local_x=px-layer_x(*layer),local_y=py-layer_y(*layer);
    int tx=floor_div(local_x,tw),ty=floor_div(local_y,th);
    const int lw=int(layer->width()),lh=int(layer->height());
    if (layer->settings.wrap_x) {
        tx=positive_mod(tx,lw); local_x=positive_mod(local_x,lw*tw);
    }
    if (layer->settings.wrap_y) {
        ty=positive_mod(ty,lh); local_y=positive_mod(local_y,lh*th);
    }
    if (!layer->valid(tx,ty)) return false;
    Tile tile=layer->get(tx,ty);
    if (tile.empty()) return false;
    if (!fine_collision) return true;
    return opaque(*set,local_x+(int(tile.x)-tx)*tw,
        local_y+(int(tile.y)-ty)*th,test);
}

bool TileMapView::overlaps(const TileRect &rect,int layer_index,TilePixelTest test) const {
    if (!map || rect.right<=rect.left || rect.bottom<=rect.top) return false;
    const TileLayer *layer=map->layer(layer_index);
    if (!layer || !layer->width() || !layer->height()) return false;
    const Tileset *set=collision_tileset(*layer);
    // The overlap condition prepares a surface even for box collisions.
    // The point condition above only requires a valid tileset entry.
    if (!set || !set->image) return false;
    if (!outside_collision && (rect.right<x-margin.left || rect.bottom<y-margin.top
        || rect.left>x+width+margin.right || rect.top>y+height+margin.bottom)) return false;
    int tw=layer->settings.tile_width,th=layer->settings.tile_height;
    if (!tw || !th) return false;
    const int origin_x=layer_x(*layer),origin_y=layer_y(*layer);
    const int l=rect.left-origin_x,t=rect.top-origin_y;
    const int r=rect.right-origin_x,b=rect.bottom-origin_y;
    int x1=floor_div(l,tw),y1=floor_div(t,th);
    int x2=floor_div(r-1,tw),y2=floor_div(b-1,th);
    const int lw=int(layer->width()),lh=int(layer->height());
    if (!layer->settings.wrap_x) { x1=std::max(0,x1); x2=std::min(lw-1,x2); }
    if (!layer->settings.wrap_y) { y1=std::max(0,y1); y2=std::min(lh-1,y2); }
    for (int xx=x1;xx<=x2;++xx) {
        for (int yy=y1;yy<=y2;++yy) {
            int tx=layer->settings.wrap_x ? positive_mod(xx,lw) : xx;
            int ty=layer->settings.wrap_y ? positive_mod(yy,lh) : yy;
            Tile tile=layer->get(tx,ty);
            if (tile.empty()) continue;
            if (!fine_collision) return true;
            int left=std::max(l,xx*tw)-xx*tw,top=std::max(t,yy*th)-yy*th;
            int right=std::min(r,(xx+1)*tw)-xx*tw,bottom=std::min(b,(yy+1)*th)-yy*th;
            for (int py=top;py<bottom;++py)
                for (int px=left;px<right;++px)
                    if (opaque(*set,int(tile.x)*tw+px,int(tile.y)*th+py,test)) return true;
        }
    }
    return false;
}

void TileMapView::render(TileRenderSink &sink,int skip_x,int skip_y) {
    if (!map || !map->layer_count() || width<=0 || height<=0) return;
    const int last=int(map->layer_count())-1;
    const int first=std::max(0,std::min(last,min_layer));
    const int end=std::max(0,std::min(last,max_layer));
    for (int index=first;index<=end;++index) {
        if (layer_callbacks) { callback_layer=index; sink.on_layer(*this,index); }
        const TileLayer *layer=map->layer(index);
        if (!layer || !layer->settings.visible || layer->empty()) continue;
        const int tw=layer->settings.tile_width,th=layer->settings.tile_height;
        if (!tw || !th) continue;
        int origin_x=layer_x(*layer),origin_y=layer_y(*layer);
        int x1=std::max(0,floor_div(x-origin_x,tw));
        int y1=std::max(0,floor_div(y-origin_y,th));
        int x2=std::min(int(layer->width()),-floor_div(origin_x-x-width,tw));
        int y2=std::min(int(layer->height()),-floor_div(origin_y-y-height,th));
        if (layer->settings.wrap_x) {
            x1=floor_div(x-origin_x,tw); x2=-floor_div(origin_x-x-width,tw);
        }
        if (layer->settings.wrap_y) {
            y1=floor_div(y-origin_y,th); y2=-floor_div(origin_y-y-height,th);
        }
        // Preserve the parallax origin and skip only whole offscreen tiles.
        if(!tile_callbacks && !layer_callbacks){
            if(skip_x>0)x1=std::max(x1,floor_div(x+skip_x-origin_x,tw));
            if(skip_y>0)y1=std::max(y1,floor_div(y+skip_y-origin_y,th));
        }
        if(x1>=x2 || y1>=y2)continue;
        if(!tile_callbacks && !layer->settings.wrap_x && !layer->settings.wrap_y &&
           layer->settings.opacity==1 && tw==8 && th==8){
            const Tileset *set=map->tileset(layer->settings.tileset);
            if(!set || !set->image)continue;
            TileGrid grid={layer->tiles().data()+y1*layer->width()+x1,int(layer->width()),x2-x1,y2-y1,
                           origin_x+x1*8,origin_y+y1*8,TileRect(x,y,x+width,y+height),accurate_clip};
            if(sink.draw_grid(*set,grid))continue;
        }
        for (int yy=y1;yy<y2;++yy) for (int xx=x1;xx<x2;++xx) {
            int tx=layer->settings.wrap_x ? positive_mod(xx,int(layer->width())) : xx;
            int ty=layer->settings.wrap_y ? positive_mod(yy,int(layer->height())) : yy;
            Tile tile=layer->get(tx,ty);
            if (tile.empty()) continue;
            TileRenderSettings settings(tile,layer->settings.tileset);
            if (tile_callbacks) {
                callback_x=tx; callback_y=ty;
                sink.on_tile(*this,settings);
            }
            if (!settings.visible) continue;
            const Tileset *set=map->tileset(settings.tileset);
            if (!set || !set->image) continue;
            TileDrawCommand c;
            c.image=set->image;
            c.x=origin_x+xx*tw+settings.offset_x;
            c.y=origin_y+yy*th+settings.offset_y;
            c.source_x=int(settings.tile.x)*tw; c.source_y=int(settings.tile.y)*th;
            c.width=tw; c.height=th;
            c.tint=settings.tint;
            c.opacity=layer->settings.opacity*settings.opacity;
            if (accurate_clip) {
                int dx=std::max(0,x-c.x),dy=std::max(0,y-c.y);
                c.x+=dx; c.y+=dy; c.source_x+=dx; c.source_y+=dy;
                c.width-=dx; c.height-=dy;
                c.width=std::min(c.width,x+width-c.x);
                c.height=std::min(c.height,y+height-c.y);
            }
            // BLTF_SAFESRC clips an out-of-range source rectangle too.
            if (c.source_x<0 || c.source_y<0) continue;
            c.width=std::min(c.width,set->width-c.source_x);
            c.height=std::min(c.height,set->height-c.source_y);
            if (c.width>0 && c.height>0) sink.draw_tile(c);
        }
    }
}

} // namespace esa
