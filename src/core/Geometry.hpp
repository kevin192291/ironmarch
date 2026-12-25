#pragma once
// Grid positions and distances on the map.

#include <algorithm>
#include <cstdlib>

namespace im {

// A tile position on the map (column x, row y).
struct P {
    int x = 0;
    int y = 0;
    constexpr bool operator==(const P&) const = default;
    constexpr bool operator!=(const P& o) const { return !(*this == o); }
    constexpr P operator+(P o) const { return {x + o.x, y + o.y}; }
    constexpr P operator-(P o) const { return {x - o.x, y - o.y}; }
    constexpr P operator*(int k) const { return {x * k, y * k}; }
};

// "Nowhere": a position no tile has.
inline constexpr P kNoPos{-1, -1};

// The four neighbours (north, east, south, west) and all eight.
inline constexpr P kDirs4[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
inline constexpr P kDirs8[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// Steps along the grid, without diagonals.
inline int manhattan(P a, P b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); }
// Steps when diagonal moves count as one.
inline int chebyshev(P a, P b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }
// Squared straight-line distance.
inline int distSq(P a, P b) {
    const int dx = a.x - b.x;
    const int dy = a.y - b.y;
    return dx * dx + dy * dy;
}

}  // namespace im
