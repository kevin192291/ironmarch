#pragma once
// Map: the grid of tiles (terrain, roads, which city stands where).

#include "core/Geometry.hpp"
#include "world/Terrain.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace im {

// A road on water is a bridge.
struct Tile {
    Terrain terrain = Terrain::Water;
    bool road = false;
    int32_t city = -1;  // id of the city on this tile (derived from the city list)
    int32_t mine = -1;  // and of the mine (derived from the mine list)
};

// Maps can hold millions of tiles, so copies share them until one is changed: reading is always
// through at() and tiles(), changing through edit() and editTiles().
class Map {
public:
    using Tiles = std::vector<Tile>;

    int w = 0;
    int h = 0;

    void resize(int width, int height);
    bool inBounds(P p) const { return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h; }
    int size() const { return w * h; }
    int index(P p) const { return p.y * w + p.x; }
    P pos(int i) const { return {i % w, i / w}; }
    const Tile& at(P p) const { return (*tiles_)[static_cast<size_t>(index(p))]; }
    const Tiles& tiles() const { return *tiles_; }
    Tile& edit(P p) { return editTiles()[static_cast<size_t>(index(p))]; }
    Tiles& editTiles();
    // The tiles as they are now; stays valid (and unchanged) whatever happens to this map.
    std::shared_ptr<const Tiles> snapshot() const { return tiles_; }

    bool isLand(P p) const { return inBounds(p) && at(p).terrain != Terrain::Water; }
    bool isBridge(P p) const { return inBounds(p) && at(p).terrain == Terrain::Water && at(p).road; }
    // Movement points needed to enter p (roads, bridges and cities always cost 1, and so does
    // every tile for aircraft), or kImpassable.
    int moveCost(P p, MoveClass mc) const;
    // Bit d set when the neighbour in kDirs4[d] has a road or a city (for drawing roads).
    int roadMask(P p) const;

private:
    std::shared_ptr<Tiles> tiles_ = std::make_shared<Tiles>();
};

}  // namespace im
