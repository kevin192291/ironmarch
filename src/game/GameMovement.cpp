// Game: moving about, and which units still have something to do this turn.

#include "game/Game.hpp"

#include <algorithm>

#include "game/GameText.hpp"
#include "game/Pathfinder.hpp"

namespace im {

MoveMap Game::moveMap(const Unit& u) const { return Pathfinder(*this).reach(u, u.pos(), u.isDone() ? 0 : std::max(0, u.movesLeft())); }

bool Game::canAct(const Unit& u) const {
    if (u.isDone()) return false;
    if (!u.hasMoved() || openableMine(u) >= 0) return true;
    if (u.capacity() > 0 && (canUnload(u) || !boardable(u).empty())) return true;
    const MoveMap mm = moveMap(u);
    if (std::find(mm.stop.begin(), mm.stop.end(), 1) != mm.stop.end()) return true;  // points left
    return !attackTargets(u, mm).empty();
}

bool Game::wantsOrders(const Unit& u) const {
    if (!canAct(u) || workedMine(u)) return false;
    return !u.hasMoved() || openableMine(u) >= 0 || (!u.cargo().empty() && canUnload(u)) || !attackTargets(u).empty();
}

int Game::readyUnits(int pid) const {
    const auto& mine = units.ownedBy(pid);
    return static_cast<int>(std::count_if(mine.begin(), mine.end(), [&](const Unit* u) { return wantsOrders(*u); }));
}

bool Game::move(int uid, P dest) {
    Unit* u = unit(uid);
    if (over || !u || u->owner() != current || u->isDone()) return false;
    const MoveMap mm = moveMap(*u);
    if (!mm.canStop(dest)) return false;
    GameEvent e;
    e.kind = Ev::Move;
    e.player = u->owner();
    e.unit = uid;
    e.from = u->pos();
    e.to = dest;
    e.path = mm.path(dest);
    events.push_back(e);
    // Moving onto a transport in the field boards it. (In a city the unit just goes in.)
    int transport = -1;
    if (!u->isAir() && !cityAt(dest))
        units.eachAt(dest, [&](const Unit& o) {
            if (o.owner() == u->owner() && o.room() > 0) transport = o.id();
        });
    u->setPos(dest);
    // It can go on with the points it has left. Stepping aboard a transport is free, whatever lies below it.
    const int cost = mm.costTo(dest) - (transport >= 0 ? map.moveCost(dest, u->moveClass()) : 0);
    if (cost > 0) u->spendMoves(cost);
    if (City* c = cityAt(dest); c && c->owner() != u->owner()) claimCity(*c, u->owner());
    if (transport >= 0) return board(uid, transport);
    if (const Mine* m = workedMine(*u))
        addMessage(u->owner(), MsgKind::Good, std::string("Our ") + u->name() + " now works the " + lower(m->name()) + ": +" + std::to_string(m->yield()) +
                                                  " credits a turn" + (m->stock > 0 ? ", and " + std::to_string(m->stock) + " are waiting there." : "."), dest);
    if (!canAct(*u)) u->finish();
    return true;
}

bool Game::wait(int uid) {
    Unit* u = unit(uid);
    if (!u || u->owner() != current || u->isDone()) return false;
    u->finish();
    return true;
}

bool Game::disband(int uid) {
    Unit* u = unit(uid);
    if (!u || u->owner() != current) return false;
    removeUnit(uid);
    return true;
}

bool Game::holdsOwnUnit(int pid, P p) const {
    bool any = false;
    units.eachAt(p, [&](const Unit& o) { any = any || o.isOwnedBy(pid); });
    return any;
}

void Game::claimCity(City& c, int pid) {
    const int old = c.owner();
    c.setOwner(pid);
    Player& p = player(pid);
    p.claimed++;
    GameEvent e;
    e.kind = Ev::Claim;
    e.player = pid;
    e.other = c.id();
    e.to = c.pos();
    e.a = old;
    events.push_back(e);
    // Who else hears of it: with many empires, only those with a city nearby.
    auto hears = [&](const Player& o) {
        if (!o.human || o.id == pid || o.id == old) return false;
        if (players.size() <= 8) return true;
        return std::any_of(cities.begin(), cities.end(), [&](const City& t) { return t.isOwnedBy(o.id) && manhattan(t.pos(), c.pos()) <= 40; });
    };
    const std::string gain = " (+" + std::to_string(c.tax()) + " credits a turn)";
    if (old == kNeutral) {
        addMessage(pid, MsgKind::Good, "We claimed " + c.name() + gain + ".", c.pos());
        for (const Player& o : players)
            if (hears(o)) addMessage(o.id, MsgKind::City, "The " + p.empire + " claimed " + c.name() + ".", c.pos());
    } else {
        Player& op = player(old);
        addMessage(pid, MsgKind::Good, "We captured " + c.name() + " from the " + op.empire + gain + "!", c.pos());
        addMessage(old, MsgKind::Bad, "The " + p.empire + " captured our city of " + c.name() + "!", c.pos());
        for (const Player& o : players)
            if (hears(o))
                addMessage(o.id, MsgKind::City, "The " + p.empire + " captured " + c.name() + " from the " + op.empire + ".", c.pos());
        if (countCities(old) == 0) eliminate(old, pid);
    }
}

}  // namespace im
