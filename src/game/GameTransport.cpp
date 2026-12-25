// Game: ground units getting on and off transport aircraft.

#include "game/Game.hpp"

#include <algorithm>

#include "game/Pathfinder.hpp"

namespace im {

const Unit* Game::transportFor(const Unit& u) const {
    if (u.isAir() || u.isDone()) return nullptr;
    for (const Unit* t : units.near(u.pos(), 1))
        if (t->owner() == u.owner() && t->room() > 0) return t;
    return nullptr;
}

std::vector<int> Game::boardable(const Unit& t) const {
    std::vector<int> out;
    for (const Unit* u : units.near(t.pos(), 1)) {
        if (static_cast<int>(out.size()) >= t.room()) break;
        if (u->owner() == t.owner() && !u->isAir() && !workedMine(*u)) out.push_back(u->id());
    }
    return out;
}

bool Game::board(int uid, int transportId) {
    Unit* u = unit(uid);
    Unit* t = unit(transportId);
    if (over || !u || !t || u->owner() != current || t->owner() != current) return false;
    if (u->isAir() || t->room() <= 0 || chebyshev(u->pos(), t->pos()) > 1) return false;
    GameEvent e;
    e.kind = Ev::Board;
    e.player = u->owner();
    e.unit = uid;
    e.other = transportId;
    e.to = t->pos();
    e.a = u->type();
    e.b = u->hp();
    events.push_back(e);
    addMessage(u->owner(), MsgKind::Info, "Our " + u->name() + " boarded the " + t->name() + " (" + std::to_string(t->cargo().size() + 1) + "/" +
                                              std::to_string(t->capacity()) + ").", t->pos());
    u->setPos(t->pos());
    t->cargo().push_back(units.take(uid));
    return true;
}

MoveMap Game::unloadMap(const Unit& t, const Unit& passenger) const {
    MoveMap mm = Pathfinder(*this).reach(passenger, t.pos(), std::max(0, passenger.movesLeft()));
    if (const City* c = cityAt(t.pos()); c && c->owner() == t.owner()) mm.stop[mm.slot(t.pos())] = 1;
    return mm;
}

bool Game::canUnload(const Unit& t) const {
    return std::any_of(t.cargo().begin(), t.cargo().end(), [&](const auto& c) { return !unloadMap(t, *c).stops().empty(); });
}

bool Game::unload(int transportId, int passenger, P dest) {
    Unit* t = unit(transportId);
    if (over || !t || t->owner() != current) return false;
    Unit::Cargo& cargo = t->cargo();
    const auto it = std::find_if(cargo.begin(), cargo.end(), [&](const auto& c) { return c->id() == passenger; });
    if (it == cargo.end() || !unloadMap(*t, **it).canStop(dest)) return false;
    const P from = t->pos();
    std::unique_ptr<Unit> out = std::move(*it);
    cargo.erase(it);
    out->setPos(from);
    // Whatever it did before boarding, only its movement points count: attacking has used them all up.
    if (out->movesLeft() > 0) out->resume();
    Unit& u = units.add(std::move(out));
    addMessage(u.owner(), MsgKind::Info, "Our " + u.name() + " got off the " + unit(transportId)->name() + ".", dest);
    if (dest == from) {  // in the city
        GameEvent e;
        e.kind = Ev::Unload;
        e.player = u.owner();
        e.unit = u.id();
        e.other = transportId;
        e.from = e.to = from;
        events.push_back(e);
    } else {
        move(passenger, dest);
    }
    if (Unit* left = unit(transportId); left && !canAct(*left)) left->finish();
    return true;
}

}  // namespace im
