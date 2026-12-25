#pragma once
// Regions: the map divided between places (cities), each tile going to the place it is cheapest
// to reach from. One pass over the map finds them all, so it suits maps of any size. The map
// generator joins neighbouring regions with roads; the AI plans long journeys region by region.

#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "world/Map.hpp"

namespace im {

struct Regions {
    // Two neighbouring regions, and the cheapest way between their places.
    struct Border {
        int a = 0, b = 0;          // places, a < b
        int cost = 0;
        int tileA = 0, tileB = 0;  // where the way crosses from a's region into b's
    };
    std::vector<int> of;      // tile -> place, -1 = out of reach of all
    std::vector<int> parent;  // tile -> next tile on the way to its place, -1 at the place
    std::vector<Border> borders;
};

// `enter(tile index)` is the cost of stepping onto a tile, 1 to 15, or 0 if nothing can.
template <class Enter>
Regions growRegions(const Map& m, const std::vector<P>& places, Enter enter) {
    constexpr int kBuckets = 16;  // more than the largest step, so a ring of buckets is a priority queue
    const size_t n = static_cast<size_t>(m.size());
    Regions r;
    r.of.assign(n, -1);
    r.parent.assign(n, -1);
    std::vector<int> dist(n, 1 << 30);
    std::array<std::vector<int>, kBuckets> ring;
    size_t waiting = 0;
    for (size_t k = 0; k < places.size(); ++k) {
        const int i = m.index(places[k]);
        dist[static_cast<size_t>(i)] = 0;
        r.of[static_cast<size_t>(i)] = static_cast<int>(k);
        ring[0].push_back(i);
        ++waiting;
    }
    std::vector<int> now;
    for (int d = 0; waiting > 0; ++d) {
        now.clear();
        now.swap(ring[static_cast<size_t>(d % kBuckets)]);
        waiting -= now.size();
        for (int i : now) {
            if (dist[static_cast<size_t>(i)] != d) continue;
            const P p = m.pos(i);
            for (P dir : kDirs4) {
                const P q = p + dir;
                if (!m.inBounds(q)) continue;
                const int qi = m.index(q);
                const int step = enter(qi);
                if (step <= 0 || d + step >= dist[static_cast<size_t>(qi)]) continue;
                dist[static_cast<size_t>(qi)] = d + step;
                r.of[static_cast<size_t>(qi)] = r.of[static_cast<size_t>(i)];
                r.parent[static_cast<size_t>(qi)] = i;
                ring[static_cast<size_t>((d + step) % kBuckets)].push_back(qi);
                ++waiting;
            }
        }
    }
    std::unordered_map<uint64_t, size_t> seen;
    auto touch = [&](int i, int j) {
        const int ri = r.of[static_cast<size_t>(i)], rj = r.of[static_cast<size_t>(j)];
        if (ri < 0 || rj < 0 || ri == rj) return;
        Regions::Border b{ri, rj, dist[static_cast<size_t>(i)] + dist[static_cast<size_t>(j)] + 1, i, j};
        if (ri > rj) b = {rj, ri, b.cost, j, i};
        const uint64_t key = static_cast<uint64_t>(b.a) << 32 | static_cast<uint32_t>(b.b);
        const auto [it, fresh] = seen.try_emplace(key, r.borders.size());
        if (fresh) r.borders.push_back(b);
        else if (b.cost < r.borders[it->second].cost) r.borders[it->second] = b;
    };
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const int i = y * m.w + x;
            if (x + 1 < m.w) touch(i, i + 1);
            if (y + 1 < m.h) touch(i, i + m.w);
        }
    return r;
}

}  // namespace im
