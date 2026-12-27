#include "tilemap.h"
#include <algorithm>
#include <climits>
#include <cstring>
#include <limits>

namespace esa {

static bool fits(std::size_t width, std::size_t height, std::size_t element_size) {
    return !width || height <= std::numeric_limits<std::size_t>::max() / width / element_size;
}

SubLayer::SubLayer(unsigned size, std::uint32_t value)
    : cell_size_(size), default_value_(value), width_(0), height_(0) {}

bool SubLayer::valid(int x, int y) const {
    return x >= 0 && y >= 0 && static_cast<std::size_t>(x) < width_
        && static_cast<std::size_t>(y) < height_;
}

bool SubLayer::resize(std::size_t width, std::size_t height) {
    if (cell_size_ != 1 && cell_size_ != 2 && cell_size_ != 4) return false;
    if (!fits(width, height, cell_size_)) return false;
    if (!width || !height) { bytes_.clear(); width_ = height_ = 0; return true; }
    if (width == width_ && height == height_) return true;
    std::vector<std::uint8_t> next(width * height * cell_size_);
    for (std::size_t i = 0; i < width * height; ++i)
        for (unsigned byte = 0; byte < cell_size_; ++byte)
            next[i * cell_size_ + byte] = static_cast<std::uint8_t>(default_value_ >> (byte * 8));
    for (std::size_t y = 0; y < std::min(height, height_); ++y)
        std::memcpy(&next[y * width * cell_size_], &bytes_[y * width_ * cell_size_],
                    std::min(width, width_) * cell_size_);
    bytes_.swap(next); width_ = width; height_ = height;
    return true;
}

void SubLayer::set(int x, int y, std::uint32_t value) {
    if (!valid(x, y)) return;
    const std::size_t at = (static_cast<std::size_t>(y) * width_ + x) * cell_size_;
    for (unsigned byte = 0; byte < cell_size_; ++byte)
        bytes_[at + byte] = static_cast<std::uint8_t>(value >> (byte * 8));
}

std::int32_t SubLayer::get(int x, int y) const {
    if (!valid(x, y)) return 0;
    const std::size_t at = (static_cast<std::size_t>(y) * width_ + x) * cell_size_;
    std::uint32_t value = 0;
    for (unsigned byte = 0; byte < cell_size_; ++byte)
        value |= static_cast<std::uint32_t>(bytes_[at + byte]) << (byte * 8);
    std::int32_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

LayerSettings::LayerSettings()
    : offset_x(0), offset_y(0), scroll_x(1), scroll_y(1), wrap_x(false), wrap_y(false),
      visible(true), opacity(1), tileset(0), collision(255), tile_width(16), tile_height(16) {}

TileLayer::TileLayer() : width_(0), height_(0) {}

bool TileLayer::valid(int x, int y) const {
    return x >= 0 && y >= 0 && static_cast<std::size_t>(x) < width_
        && static_cast<std::size_t>(y) < height_;
}

bool TileLayer::resize(std::size_t width, std::size_t height) {
    if (!fits(width, height, sizeof(Tile))) return false;
    if (!width || !height) { width = height = 0; }
    if (width == width_ && height == height_) return true;
    std::vector<Tile> next(width * height);
    for (std::size_t y = 0; y < std::min(height, height_); ++y)
        std::copy(tiles_.begin() + y * width_, tiles_.begin() + y * width_ + std::min(width, width_),
                  next.begin() + y * width);
    // ESA creates sublayers after sizing a layer. Existing sublayer resize is
    // not used by its event stream; keep dimensions coherent for future users.
    for (std::size_t i = 0; i < sublayers.size(); ++i)
        if (!sublayers[i].resize(width, height)) return false;
    tiles_.swap(next); width_ = width; height_ = height;
    occupied_=0;
    for (auto tile:tiles_) occupied_+=!tile.empty();
    return true;
}

void TileLayer::set(int x, int y, int tx, int ty) {
    if (!valid(x, y)) return;
    Tile &cell=tiles_[static_cast<std::size_t>(y) * width_ + x];
    Tile next(tx,ty);
    if(cell.empty()!=next.empty()){
        if(next.empty())--occupied_;
        else ++occupied_;
    }
    cell=next;
}
void TileLayer::clear(int x, int y) { set(x, y, -1, -1); }
void TileLayer::clear() {
    if(occupied_)std::fill(tiles_.begin(), tiles_.end(), Tile());
    occupied_=0;
}
Tile TileLayer::get(int x, int y) const {
    return valid(x, y) ? tiles_[static_cast<std::size_t>(y) * width_ + x] : Tile();
}

void TileLayer::fill(int left, int top, int right, int bottom, int tx, int ty) {
    if (left >= static_cast<int>(width_) || top >= static_cast<int>(height_) || right < 0 || bottom < 0) return;
    left = std::max(0, left); top = std::max(0, top);
    right = std::min(static_cast<int>(width_) - 1, right);
    bottom = std::min(static_cast<int>(height_) - 1, bottom);
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) set(x, y, tx, ty);
}

bool TileLayer::add_sublayer(unsigned size, std::uint32_t value) {
    SubLayer sublayer(size, value);
    if (!sublayer.resize(width_, height_)) return false;
    sublayers.push_back(sublayer);
    return true;
}

TileMap::TileMap(unsigned width, unsigned height)
    : selected_layer_(-1), selected_tileset_(-1), tile_width(width), tile_height(height) {}

bool TileMap::add_layer(int width, int height) {
    if (width < 0 || height < 0) return false;
    TileLayer next;
    next.settings.tile_width = static_cast<std::uint16_t>(tile_width);
    next.settings.tile_height = static_cast<std::uint16_t>(tile_height);
    if (!next.resize(width, height)) return false;
    layers_.push_back(next); selected_layer_ = static_cast<int>(layers_.size()) - 1;
    return true;
}
void TileMap::select_layer(int index) { selected_layer_ = layer(index) ? index : -1; }
TileLayer *TileMap::current_layer() { return layer(selected_layer_); }
const TileLayer *TileMap::layer(int index) const {
    return index >= 0 && static_cast<std::size_t>(index) < layers_.size() ? &layers_[index] : 0;
}
TileLayer *TileMap::layer(int index) {
    return index >= 0 && static_cast<std::size_t>(index) < layers_.size() ? &layers_[index] : 0;
}
void TileMap::add_tilesets(const std::vector<Tileset>& images) {
    // Action 25 restores the previous current tileset after appending images.
    tilesets_.insert(tilesets_.end(), images.begin(), images.end());
}
void TileMap::clear_tilesets() { tilesets_.clear(); selected_tileset_ = -1; }
const Tileset *TileMap::tileset(int index) const {
    return index >= 0 && static_cast<std::size_t>(index) < tilesets_.size() ? &tilesets_[index] : 0;
}
int TileMap::tileset_width(int index) const { const Tileset *v = tileset(index); return v && v->image ? v->width : 0; }
int TileMap::tileset_height(int index) const { const Tileset *v = tileset(index); return v && v->image ? v->height : 0; }
int TileMap::layer_width(int index) const { const TileLayer *v = layer(index); return v ? static_cast<int>(v->width()) : 0; }
int TileMap::layer_height(int index) const { const TileLayer *v = layer(index); return v ? static_cast<int>(v->height()) : 0; }
int TileMap::layer_tileset_x(int index, int x, int y) const {
    const TileLayer *v = layer(index);
    if (!v || !v->valid(x, y)) return -1;
    const int value = v->get(x, y).x;
    return value == 255 ? -1 : value;
}
std::int32_t TileMap::sublayer_int(int index, int sub, int x, int y) const {
    const TileLayer *v = layer(index);
    return v && sub >= 0 && static_cast<std::size_t>(sub) < v->sublayers.size()
        ? v->sublayers[sub].get(x, y) : 0;
}

} // namespace esa
