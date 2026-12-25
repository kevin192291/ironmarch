#pragma once
// MapData: a map as it is before anyone plays on it (what a map file holds), and the generator
// that makes new ones. No empire has a place on it yet: bases are founded when a game starts, so
// one map can be played again with other rivals and another base.

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/Random.hpp"
#include "world/Map.hpp"
#include "world/Mine.hpp"

namespace im {

struct CitySite {
    P pos;
    int size = 1;  // 1 village, 2 town, 3 city
    std::string name;
};

struct MineSite {
    P pos;
    MineKind kind = MineKind::Gold;
};

struct MapData {
    std::string name;
    Map map;
    std::vector<CitySite> cities;
    std::vector<MineSite> mines;
};

// Makes up city names, never the same one twice.
class CityNames {
public:
    void use(const std::string& name) { used_.insert(name); }
    std::string next(Rng& rng);

private:
    std::unordered_set<std::string> used_;
};

// A continent, a coast, inland country with lakes or a land among islands, with rivers, mountain
// ranges, belts of forest, and cold and dry regions. All cities stand on the largest landmass, joined
// by roads and bridges; islands may have mines. The same size and seed always give the same map. False if no usable map came out (only for very small sizes).
bool generateMap(MapData& out, int w, int h, uint64_t seed);

// Gold and coal mines in the hills and wood mills in the forests, clear of cities and roads. Each can
// be reached on wheels from the cities, except a few on islands.
void placeMines(MapData& m, Rng& rng);

// What a road costs to build onto a tile (1 to 15): open ground is cheap, 0 = not possible. Water up to
// 3 tiles wide can be bridged.
int roadCost(const Map& map, P p);
// Makes `p` a road tile (on water, a bridge); trees, hills and swamp in the way are cleared.
void layRoad(Map& map, P p);
// The tiles between `from` and the nearest road or city, `from` left out. False if there is none in reach.
bool roadToNetwork(const Map& map, P from, std::vector<P>& path);

// The sizes random maps come in, by the longer side.
enum class MapSize { Any, Small, Medium, Large, Count };
struct MapSizeInfo {
    const char* name;
    int lo, hi;  // the longer side
};
const MapSizeInfo& mapSizeInfo(MapSize s);
// Picks a width and height. Common sizes (100x100 above all) come up more often than odd ones.
P randomMapSize(MapSize s, Rng& rng);

}  // namespace im
