#pragma once
// Map: the grid of tiles (terrain, roads, which city stands where), and the map generator.

#include "core/Geometry.hpp"
#include "core/Random.hpp"
#include "core/Constants.hpp"
#include "world/Terrain.hpp"

#include <cstdint>
#include <vector>

namespace im {

struct Tile {
    Terrain terrain = Terrain::Water;
    bool road = false;
    int16_t city = -1;  // id of the city on this tile (derived from the city list)
};

struct Map {
    int w = 0;
    int h = 0;
    std::vector<Tile> tiles;

    void resize(int width, int height);
    bool inBounds(P p) const { return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h; }
    int index(P p) const { return p.y * w + p.x; }
    P pos(int i) const { return {i % w, i / w}; }
    Tile& at(P p) { return tiles[static_cast<size_t>(index(p))]; }
    const Tile& at(P p) const { return tiles[static_cast<size_t>(index(p))]; }
    bool isLand(P p) const { return inBounds(p) && at(p).terrain != Terrain::Water; }
    // Movement points needed to enter p (roads and cities always cost 1), or kImpassable.
    int moveCost(P p, MoveClass mc) const;
    // Bit d set when the neighbour in kDirs4[d] has a road or a city (for drawing roads).
    int roadMask(P p) const;
};

struct CitySite {
    P pos;
    int size = 1;
    int player = -1;  // >= 0 for a starting capital
};

struct MapGenResult {
    std::vector<CitySite> cities;
    bool ok = false;
};

// One main continent with every city on it, all cities joined by roads.
MapGenResult generateMap(Map& map, int w, int h, int players, uint64_t seed);

}  // namespace im
