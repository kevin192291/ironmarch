#include "TestHelpers.hpp"

#include <stdexcept>

namespace im::test {

std::unique_ptr<Game> newGame(uint64_t seed) {
    auto g = std::make_unique<Game>();
    GameSettings s;
    s.numPlayers = 2;
    s.numHumans = 0;
    s.seed = seed;
    if (!g->newGame(s)) throw std::runtime_error("map generation failed");
    g->events.clear();
    return g;
}

City& capitalOf(Game& g, int pid) {
    for (City& c : g.cities)
        if (c.isCapital() && c.isOwnedBy(pid)) return c;
    throw std::runtime_error("no capital");
}

P freeLandBeside(const Game& g, P p) {
    for (P d : kDirs4) {
        const P q = p + d;
        if (g.map.inBounds(q) && g.map.isLand(q) && !g.cityAt(q) && !g.unitAt(q)) return q;
    }
    return kNoPos;
}

std::pair<P, P> freeNeighbours(const Game& g) {
    for (int i = 0; i < g.map.w * g.map.h; ++i) {
        const P a = g.map.pos(i);
        if (!g.map.isLand(a) || g.cityAt(a) || g.unitAt(a)) continue;
        if (const P b = freeLandBeside(g, a); b != kNoPos) return {a, b};
    }
    throw std::runtime_error("no free land");
}

Unit& place(Game& g, int type, int owner, P pos) {
    return g.units.add(UnitCatalog::instance().create(type, g.nextUnitId++, owner, pos));
}

}  // namespace im::test
