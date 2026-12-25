#include "game/Pathfinder.hpp"

#include <algorithm>
#include <queue>

#include "game/Game.hpp"

namespace im {

MoveMap Pathfinder::reach(const Unit& u, P from, int reach) const {
    MoveMap mm;
    // Every step costs at least 1, so this box holds everywhere it can get to.
    const P lo{std::max(0, from.x - reach), std::max(0, from.y - reach)};
    const P hi{std::min(game_.map.w - 1, from.x + reach), std::min(game_.map.h - 1, from.y + reach)};
    mm.corner = lo;
    mm.w = hi.x - lo.x + 1;
    mm.h = hi.y - lo.y + 1;
    const size_t n = static_cast<size_t>(mm.w * mm.h);
    mm.cost.assign(n, -1);
    mm.parent.assign(n, -1);
    mm.stop.assign(n, 0);
    mm.cost[mm.slot(from)] = 0;
    if (reach == 0) return mm;
    const Occupants occupants = whoIsWhere(u, mm);
    spread(mm, u, from, reach, occupants);
    for (size_t i = 0; i < n; ++i)
        if (mm.cost[i] >= 0) mm.stop[i] = mayStop(u, mm.tile(i), occupants[i]);
    mm.stop[mm.slot(from)] = 0;
    return mm;
}

// Aircraft never block ground units. Stealth aircraft the owner cannot see are left out: the map must not
// give them away.
Pathfinder::Occupants Pathfinder::whoIsWhere(const Unit& u, const MoveMap& mm) const {
    Occupants occ(mm.cost.size(), 0);
    for (const Unit* o : game_.units.inBox(mm.corner, mm.corner + P{mm.w - 1, mm.h - 1})) {
        uint8_t& here = occ[mm.slot(o->pos())];
        if (o->owner() == u.owner()) here |= o->room() > 0 ? Own | Transport : Own;
        else if (!o->isAir()) here |= FoeGround;
        else if (game_.canSee(u.owner(), *o)) here |= FoeAir;
    }
    return occ;
}

// Dijkstra's algorithm: always goes on from the cheapest tile found so far.
void Pathfinder::spread(MoveMap& mm, const Unit& u, P from, int reach, const Occupants& occ) const {
    const size_t start = mm.slot(from);
    using Node = std::pair<int, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    open.push({0, static_cast<int>(start)});
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != mm.cost[static_cast<size_t>(i)]) continue;
        const P p = mm.tile(static_cast<size_t>(i));
        // An unowned city stops movement: entering it claims it. Aircraft just fly over.
        if (static_cast<size_t>(i) != start && !u.isAir()) {
            const City* c = game_.cityAt(p);
            if (c && c->owner() != u.owner()) continue;
        }
        for (P dir : kDirs4) {
            const P q = p + dir;
            if (!mm.covers(q)) continue;
            const size_t qi = mm.slot(q);
            const int step = game_.map.moveCost(q, u.moveClass());
            if (step >= kImpassable || d + step > reach) continue;
            if (!u.isAir() && (occ[qi] & FoeGround)) continue;  // enemies block the way
            if (mm.cost[qi] >= 0 && mm.cost[qi] <= d + step) continue;
            mm.cost[qi] = d + step;
            mm.parent[qi] = i;
            open.push({d + step, static_cast<int>(qi)});
        }
    }
}

bool Pathfinder::mayStop(const Unit& u, P tile, uint8_t here) const {
    // Your own cities hold any number of units; others are for ground units to claim.
    if (const City* c = game_.cityAt(tile)) return c->owner() == u.owner() || !u.isAir();
    if (here & Own) return !u.isAir() && (here & Transport);  // step aboard
    return !u.isAir() || !(here & (FoeGround | FoeAir));
}

}  // namespace im
