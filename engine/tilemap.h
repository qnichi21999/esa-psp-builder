#ifndef ESA_TILEMAP_H
#define ESA_TILEMAP_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace esa {

// TileMap's two coordinates are bytes, not a linear tile index. Both 0xff
// together identify an empty cell. References: clickteam-plugin/TileMap,
// Tile.h and Main.cpp (public domain).
struct Tile {
    std::uint8_t x, y;
    Tile(int tx = -1, int ty = -1)
        : x(static_cast<std::uint8_t>(tx)), y(static_cast<std::uint8_t>(ty)) {}
    bool empty() const { return x == 255 && y == 255; }
};

class SubLayer {
    unsigned cell_size_;
    std::uint32_t default_value_;
    std::size_t width_, height_;
    std::vector<std::uint8_t> bytes_;
public:
    explicit SubLayer(unsigned cell_size = 1, std::uint32_t default_value = 0);
    bool resize(std::size_t width, std::size_t height);
    bool valid(int x, int y) const;
    void set(int x, int y, std::uint32_t value);
    std::int32_t get(int x, int y) const;
    unsigned cell_size() const { return cell_size_; }
    std::size_t width() const { return width_; }
    std::size_t height() const { return height_; }
    const std::vector<std::uint8_t>& bytes() const { return bytes_; }
};

struct LayerSettings {
    int offset_x, offset_y;
    float scroll_x, scroll_y;
    bool wrap_x, wrap_y, visible;
    float opacity;
    std::uint8_t tileset, collision;
    std::uint16_t tile_width, tile_height;
    LayerSettings();
};

class TileLayer {
    std::size_t width_, height_;
    std::vector<Tile> tiles_;
    std::size_t occupied_=0;
public:
    LayerSettings settings;
    std::vector<SubLayer> sublayers;
    TileLayer();
    bool resize(std::size_t width, std::size_t height);
    bool valid(int x, int y) const;
    void set(int x, int y, int tile_x, int tile_y);
    void clear(int x, int y);
    void clear();
    void fill(int left, int top, int right, int bottom, int tile_x, int tile_y);
    Tile get(int x, int y) const;
    bool add_sublayer(unsigned cell_size, std::uint32_t default_value);
    std::size_t width() const { return width_; }
    std::size_t height() const { return height_; }
    const std::vector<Tile>& tiles() const { return tiles_; }
    bool empty() const { return !occupied_; }
};

// The resource backend owns image storage; the map refers to it and retains the
// source image dimensions. No Windows, SDL, graphics or file API is used here.
struct Tileset {
    void *image;
    int width, height;
    Tileset(void *value = 0, int w = 0, int h = 0) : image(value), width(w), height(h) {}
};

class TileMap {
    std::vector<TileLayer> layers_;
    std::vector<Tileset> tilesets_;
    int selected_layer_, selected_tileset_;
public:
    unsigned tile_width, tile_height;
    explicit TileMap(unsigned width = 8, unsigned height = 8);
    bool add_layer(int width, int height);
    void select_layer(int index);
    TileLayer *current_layer();
    const TileLayer *layer(int index) const;
    TileLayer *layer(int index);
    std::size_t layer_count() const { return layers_.size(); }
    void add_tilesets(const std::vector<Tileset>& images);
    void clear_tilesets();
    const Tileset *tileset(int index) const;
    int tileset_width(int index) const;
    int tileset_height(int index) const;
    int layer_width(int index) const;
    int layer_height(int index) const;
    int layer_tileset_x(int index, int x, int y) const;
    std::int32_t sublayer_int(int index, int sublayer, int x, int y) const;
    int selected_layer() const { return selected_layer_; }
};

} // namespace esa
#endif
