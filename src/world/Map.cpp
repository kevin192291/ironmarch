#include "world/Map.hpp"

namespace im {

void Map::resize(int width, int height) {
    w = width;
    h = height;
    tiles_ = std::make_shared<Tiles>(static_cast<size_t>(w) * static_cast<size_t>(h));
}

Map::Tiles& Map::editTiles() {
    if (tiles_.use_count() > 1) tiles_ = std::make_shared<Tiles>(*tiles_);
    return *tiles_;
}

int Map::moveCost(P p, MoveClass mc) const {
    if (!inBounds(p)) return kImpassable;
    if (mc == MC_Air) return 1;  // aircraft fly over everything
    const Tile& t = at(p);
    if (t.road || t.city >= 0) return 1;
    return terrainInfo(t.terrain).moveCost[mc];
}

int Map::roadMask(P p) const {
    int m = 0;
    for (int d = 0; d < 4; ++d) {
        const P q = p + kDirs4[d];
        if (inBounds(q) && (at(q).road || at(q).city >= 0)) m |= 1 << d;
    }
    return m;
}

}  // namespace im
