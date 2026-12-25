#pragma once
// CityGraph: which cities are next to which, and how far apart. Searching a map of millions of
// tiles for every unit is far too slow, so the AI searches only near a unit, and plans longer
// journeys from city to city with this.

#include <memory>
#include <vector>

#include "game/Game.hpp"
#include "world/Map.hpp"

namespace im {

class CityGraph {
public:
    struct Link {
        int city;
        int cost;  // movement points on foot
    };

    explicit CityGraph(const Game& g);
    // Still right for this game? (The map and its cities do not change once a game has started.)
    bool fits(const Game& g) const { return tiles_ == g.map.snapshot() && links_.size() == g.cities.size(); }

    // The city whose surroundings a tile belongs to, or -1 if it is cut off from all of them.
    int cityNear(const Game& g, P p) const { return near_[static_cast<size_t>(g.map.index(p))]; }
    const std::vector<Link>& neighbours(int city) const { return links_[static_cast<size_t>(city)]; }

private:
    std::shared_ptr<const Map::Tiles> tiles_;
    std::vector<int> near_;
    std::vector<std::vector<Link>> links_;
};

}  // namespace im
