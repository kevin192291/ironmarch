#include "ai/CityGraph.hpp"

#include "world/Regions.hpp"

namespace im {

CityGraph::CityGraph(const Game& g) : tiles_(g.map.snapshot()), links_(g.cities.size()) {
    std::vector<P> places;
    places.reserve(g.cities.size());
    for (const City& c : g.cities) places.push_back(c.pos());
    Regions r = growRegions(g.map, places, [&](int i) {
        const int cost = g.map.moveCost(g.map.pos(i), MC_Foot);
        return cost >= kImpassable ? 0 : cost;
    });
    near_ = std::move(r.of);
    for (const Regions::Border& b : r.borders) {
        links_[static_cast<size_t>(b.a)].push_back({b.b, b.cost});
        links_[static_cast<size_t>(b.b)].push_back({b.a, b.cost});
    }
}

}  // namespace im
