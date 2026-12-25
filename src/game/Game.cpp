// Game: finding units, cities and mines, and the message log.

#include "game/Game.hpp"

#include <algorithm>

namespace im {

namespace {

// Which of two units on one tile stands for it: ground units before aircraft, then the strongest.
bool standsAbove(const Unit& a, const Unit& b) {
    return a.isAir() != b.isAir() ? !a.isAir() : a.holdStrength() > b.holdStrength();
}

}  // namespace

Unit* Game::unit(int id) { return units.find(id); }

const Unit* Game::unit(int id) const { return units.find(id); }

Unit* Game::unitAt(P p) {
    Unit* best = nullptr;
    units.eachAt(p, [&](Unit& u) {
        if (!best || standsAbove(u, *best)) best = &u;
    });
    return best;
}

const Unit* Game::unitAt(P p) const { return const_cast<Game*>(this)->unitAt(p); }

const Unit* Game::unitAt(P p, int viewer) const {
    const Unit* best = nullptr;
    units.eachAt(p, [&](const Unit& u) {
        if (!canSee(viewer, u)) return;
        const bool mine = u.isOwnedBy(viewer);
        if (!best || (mine != best->isOwnedBy(viewer) ? mine : standsAbove(u, *best))) best = &u;
    });
    return best;
}

const Unit* Game::groundUnitAt(P p) const {
    const Unit* u = unitAt(p);
    return u && !u->isAir() ? u : nullptr;
}

std::vector<int> Game::unitsAt(P p) const {
    std::vector<const Unit*> here;
    units.eachAt(p, [&](const Unit& u) { here.push_back(&u); });
    std::stable_sort(here.begin(), here.end(), [](const Unit* a, const Unit* b) { return standsAbove(*a, *b); });
    std::vector<int> ids;
    for (const Unit* u : here) ids.push_back(u->id());
    return ids;
}

std::vector<int> Game::unitsAt(P p, int viewer) const {
    std::vector<int> ids = unitsAt(p);
    std::erase_if(ids, [&](int id) { return !canSee(viewer, *unit(id)); });
    return ids;
}

int Game::countAt(P p) const {
    int n = 0;
    units.eachAt(p, [&](const Unit&) { ++n; });
    return n;
}

bool Game::canSeeAt(int pid, const Unit& u, P where) const {
    if (!u.isStealth() || u.isOwnedBy(pid)) return true;
    for (const City& c : cities) {
        if (!c.isOwnedBy(pid)) continue;
        const int r = c.radarRange();
        if (r > 0 && distSq(c.pos(), where) <= r * r + r) return true;
    }
    return false;
}

City* Game::city(int id) { return id >= 0 && id < static_cast<int>(cities.size()) ? &cities[static_cast<size_t>(id)] : nullptr; }

const City* Game::city(int id) const {
    return id >= 0 && id < static_cast<int>(cities.size()) ? &cities[static_cast<size_t>(id)] : nullptr;
}

City* Game::cityAt(P p) { return map.inBounds(p) ? city(map.at(p).city) : nullptr; }

const City* Game::cityAt(P p) const { return map.inBounds(p) ? city(map.at(p).city) : nullptr; }

Mine* Game::mineAt(P p) { return map.inBounds(p) && map.at(p).mine >= 0 ? &mines[static_cast<size_t>(map.at(p).mine)] : nullptr; }

const Mine* Game::mineAt(P p) const { return const_cast<Game*>(this)->mineAt(p); }

int Game::countCities(int pid) const {
    int n = 0;
    for (const City& c : cities)
        if (c.owner() == pid) ++n;
    return n;
}

int Game::countUnits(int pid) const { return static_cast<int>(units.ownedBy(pid).size()); }

void Game::addMessage(int pid, MsgKind kind, std::string text, P where) {
    if (pid >= static_cast<int>(players.size())) return;
    if (pid >= 0 && !player(pid).human) return;
    log.push_back({turn, pid, kind, std::move(text), where});
    if (log.size() > 500) log.erase(log.begin(), log.begin() + 100);
}

}  // namespace im
