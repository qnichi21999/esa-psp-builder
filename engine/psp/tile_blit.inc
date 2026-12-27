// Fast path for the game's 8x8, unscaled layers. Atlas metadata belongs to the
// texture slot, not the room. Clear it whenever a slot is freed and recycled.
bool psp_blit_grid(unsigned tex,const esa::Tileset &set,const esa::TileGrid &g,int dx,int dy){
    if(effect!=Render::NONE||!tex||tex>=4096||!slots[tex].pixels)return false;
    const auto &s=slots[tex];
    auto &dst=target();
    if(!dst.pixels||s.pixels==dst.pixels||s.w!=set.width||s.h!=set.height||
       (s.w&7)||(s.h&7))return false;
    dx+=Render::offset[0]+view[0];dy+=Render::offset[1]+view[1];
    int l=0,r=dst.w,top=0,b=dst.h;
    if(g.clipped){
        l=std::max(l,g.clip.left+dx);r=std::min(r,g.clip.right+dx);
        top=std::max(top,g.clip.top+dy);b=std::min(b,g.clip.bottom+dy);
    }
    if(clipped){
        l=std::max(l,clip[0]);r=std::min(r,clip[2]);
        top=std::max(top,clip[1]);b=std::min(b,clip[3]);
    }
    if(l>=r||top>=b||(blend&&s.alpha==PSP_EMPTY))return true;
    const int cols=s.w/8,rows=s.h/8;
    unsigned char *alpha=tile_alpha[tex];
    // Only classify immutable textures transferred to us by Image.
    if(!alpha && s.alpha==PSP_BINARY){
        alpha=tile_alpha[tex]=static_cast<unsigned char*>(calloc(cols*rows,1));
    }
    const int origin_x=g.x+dx,origin_y=g.y+dy;
    const esa::Tile *row=g.tiles;
    Surface src=s;
    for(int j=0;j<g.rows;++j,row+=g.pitch){
        int y=origin_y+8*j,first=std::max(y,top),last=std::min(y+8,b);
        if(first>=last)continue;
        for(int i=0;i<g.cols;++i){
            const auto v=row[i];
            if(v.empty()||v.x>=cols||v.y>=rows)continue;
            int x=origin_x+8*i,left=std::max(x,l),right=std::min(x+8,r);
            if(left>=right)continue;
            int sx=v.x*8,sy=v.y*8;
            if(alpha){
                unsigned char &kind=alpha[int(v.y)*cols+v.x];
                if(!kind){
                    Pixel all=~0u,any=0;
                    const Pixel *p=s.pixels+sy*s.w+sx;
                    for(int t=0;t<8;++t,p+=s.w)
                        for(int k=0;k<8;++k){all&=p[k];any|=p[k];}
                    kind=(all>>24)?PSP_OPAQUE:(any>>24)?PSP_BINARY:PSP_EMPTY;
                }
                if(kind==PSP_EMPTY && blend)continue;
                src.alpha=PspAlpha(kind);
            }
            blit(src,dst,left,first,sx+left-x,sy+first-y,right-left,last-first);
        }
    }
    return true;
}
