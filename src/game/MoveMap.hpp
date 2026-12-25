#pragma once
// MoveMap: where a unit can go this turn, and how it gets there. The Pathfinder makes them.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/Geometry.hpp"

namespace im {

struct MoveMap {
    // Covers only a box around the unit, as far as it could possibly get; everything outside is out of reach.
    P corner = kNoPos;
    int w = 0;
    int h = 0;
    std::vector<int> cost;  // -1 = cannot reach
    std::vector<int> parent;
    std::vector<uint8_t> stop;  // 1 = may end its move here

    bool covers(P p) const { return p.x >= corner.x && p.y >= corner.y && p.x < corner.x + w && p.y < corner.y + h; }
    size_t slot(P p) const { return static_cast<size_t>((p.y - corner.y) * w + p.x - corner.x); }
    P tile(size_t slot) const { return corner + P{static_cast<int>(slot) % w, static_cast<int>(slot) / w}; }
    int costTo(P p) const { return covers(p) ? cost[slot(p)] : -1; }
    bool canStop(P p) const { return covers(p) && stop[slot(p)] != 0; }
    std::vector<P> stops() const;  // every tile it may end its move on, row by row
    std::vector<P> path(P dest) const;  // start..dest, empty if unreachable
};

}  // namespace im
