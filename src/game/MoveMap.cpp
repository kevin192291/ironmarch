#include "game/MoveMap.hpp"

#include <algorithm>

namespace im {

std::vector<P> MoveMap::stops() const {
    std::vector<P> out;
    for (size_t i = 0; i < stop.size(); ++i)
        if (stop[i]) out.push_back(tile(i));
    return out;
}

std::vector<P> MoveMap::path(P dest) const {
    std::vector<P> out;
    if (costTo(dest) < 0) return out;
    for (int i = static_cast<int>(slot(dest)); i >= 0; i = parent[static_cast<size_t>(i)]) out.push_back(tile(static_cast<size_t>(i)));
    std::reverse(out.begin(), out.end());
    return out;
}

}  // namespace im
