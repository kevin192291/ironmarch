// Game: who can attack what, from where, and what happens.

#include "game/Game.hpp"

#include <algorithm>
#include <tuple>

#include "game/Combat.hpp"
#include "game/GameText.hpp"

namespace im {

bool Game::isEnemyTarget(const Unit& a, const Unit& d) const {
    return a.owner() != d.owner() && a.canTarget(d) && canSee(a.owner(), d);
}

const Unit* Game::defenderAt(const Unit& a, P from, P target) const {
    const Unit* best = nullptr;
    AttackPreview bp;
    units.eachAt(target, [&](const Unit& d) {
        if (!isEnemyTarget(a, d)) return;
        const AttackPreview pv = preview(a, from, d);
        // Prefer a defender that survives, then the one left healthiest, then the one hitting back hardest.
        const auto key = [](const AttackPreview& v, const Unit& u) { return std::make_tuple(!v.kills, u.hp() - v.dmg, v.counter); };
        if (!best || key(pv, d) > key(bp, *best)) {
            best = &d;
            bp = pv;
        }
    });
    return best;
}

int Game::defensePct(P p) const {
    if (const City* c = cityAt(p)) return c->defensePct();
    return terrainInfo(map.at(p).terrain).defensePct;
}

int Game::defensePct(const Unit& u, P p) const { return u.isAir() ? 0 : defensePct(p); }

std::vector<P> Game::attackTargets(const Unit& u) const { return attackTargets(u, moveMap(u)); }

std::vector<P> Game::attackTargets(const Unit& u, const MoveMap& mm) const {
    std::vector<P> out;
    if (u.isDone()) return out;
    for (const Unit* e : units.near(u.pos(), std::max(0, u.movesLeft()) + u.maxRange() + 1))
        if (isEnemyTarget(u, *e) && attackSpot(u, e->pos(), mm) != kNoPos) out.push_back(e->pos());
    std::sort(out.begin(), out.end(), [](P a, P b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

P Game::attackSpot(const Unit& u, P target) const { return attackSpot(u, target, moveMap(u)); }

P Game::attackSpot(const Unit& u, P target, const MoveMap& mm) const {
    if (u.isDone()) return kNoPos;
    if (u.canHit(u.pos(), target)) return u.isGun() && u.hasMoved() ? kNoPos : u.pos();
    if (u.isGun() || u.movesLeft() <= 0) return kNoPos;
    P best = kNoPos;
    int bestScore = -1 << 30;
    auto consider = [&](P q) {
        if (!mm.canStop(q) || !u.canHit(q, target)) return;
        const City* c = cityAt(q);
        if (c ? c->owner() != u.owner() : !u.isAir() && holdsOwnUnit(u.owner(), q)) return;  // it would claim the city, or board
        const int score = defensePct(u, q) * 10 - mm.costTo(q);
        if (score > bestScore) {
            bestScore = score;
            best = q;
        }
    };
    if (u.isRanged()) {
        const int r = u.maxRange();
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) consider(target + P{dx, dy});
    } else {
        for (P dir : kDirs4) consider(target + dir);
    }
    return best;
}

AttackPreview Game::preview(const Unit& a, P from, const Unit& d) const {
    AttackPreview pv;
    pv.dmg = std::min(combat::strike(a, a.hp(), d, defensePct(d, d.pos())), d.hp());
    pv.kills = pv.dmg >= d.hp();
    if (!pv.kills && d.canStrikeBack(d.pos(), from) && d.canTarget(a) && canSeeAt(d.owner(), a, from)) {
        pv.counter = std::min(combat::strike(d, d.hp() - pv.dmg, a, defensePct(a, from)), a.hp());
        pv.dies = pv.counter >= a.hp();
    }
    return pv;
}

bool Game::attack(int uid, P target) {
    Unit* u = unit(uid);
    if (over || !u || u->owner() != current || u->isDone()) return false;
    const MoveMap mm = moveMap(*u);
    const P spot = attackSpot(*u, target, mm);
    if (spot == kNoPos) return false;
    const Unit* found = defenderAt(*u, spot, target);
    if (!found) return false;
    Unit* d = unit(found->id());
    if (spot != u->pos()) {
        GameEvent e;
        e.kind = Ev::Move;
        e.player = u->owner();
        e.unit = uid;
        e.from = u->pos();
        e.to = spot;
        e.path = mm.path(spot);
        events.push_back(e);
        u->setPos(spot);
    }
    u->markMoved();
    u->finish();
    const AttackPreview pv = preview(*u, spot, *d);
    u->addExp();
    GameEvent e;
    e.kind = Ev::Attack;
    e.player = u->owner();
    e.unit = uid;
    e.other = d->id();
    e.from = spot;
    e.to = target;
    e.a = pv.dmg;
    e.b = pv.counter;
    e.hpA = u->hp();
    e.hpB = d->hp();
    events.push_back(e);

    Player& ap = player(u->owner());
    Player& dp = player(d->owner());
    const std::string an = u->name();
    const std::string dn = d->name();
    // Someone hit by a stealth aircraft they cannot see is not told what or whose it was.
    const std::string attacker = canSee(dp.id, *u) ? article(ap.adjective()) + " " + ap.adjective() + " " + an : "an unseen aircraft";
    const int aboard = static_cast<int>(d->cargo().size());
    const std::string lost = aboard == 0 ? "" : " with the " + std::to_string(aboard) + (aboard == 1 ? " unit" : " units") + " aboard";
    const int aid = u->id(), did = d->id();
    d->takeDamage(pv.dmg);
    if (pv.kills) {
        u->addKill();
        ap.kills++;
        dp.losses += 1 + aboard;
        addMessage(ap.id, MsgKind::Combat, "Our " + an + " destroyed " + article(dp.adjective()) + " " + dp.adjective() + " " + dn + lost + ".", target);
        addMessage(dp.id, MsgKind::Bad, "Our " + dn + " was destroyed" + lost + " by " + attacker + ".", target);
        removeUnit(did);
        return true;
    }
    u->takeDamage(pv.counter);
    if (pv.dies) {
        dp.kills++;
        ap.losses++;
        if (Unit* dd = unit(did)) dd->addKill();
        addMessage(ap.id, MsgKind::Bad, "Our " + an + " was destroyed attacking " + article(dp.adjective()) + " " + dp.adjective() + " " + dn + ".", target);
        addMessage(dp.id, MsgKind::Good, "Our " + dn + " destroyed an attacking " + ap.adjective() + " " + an + "!", target);
        removeUnit(aid);
        return true;
    }
    addMessage(ap.id, MsgKind::Combat,
               "Our " + an + " hit " + article(dp.adjective()) + " " + dp.adjective() + " " + dn + " for " + std::to_string(pv.dmg) +
                   " HP" + (pv.counter > 0 ? " and took " + std::to_string(pv.counter) + "." : "."),
               target);
    addMessage(dp.id, MsgKind::Combat,
               "Our " + dn + " was hit by " + attacker + " for " +
                   std::to_string(pv.dmg) + " HP.",
               target);
    return true;
}

std::vector<int> Game::squad(const Unit& u) const {
    std::vector<int> out;
    if (!canAct(u)) return out;
    std::vector<const Unit*> list;
    units.eachAt(u.pos(), [&](const Unit& o) {
        if (o.owner() == u.owner() && o.type() == u.type() && canAct(o)) list.push_back(&o);
    });
    std::stable_sort(list.begin(), list.end(), [](const Unit* a, const Unit* b) { return a->hp() > b->hp(); });
    for (const Unit* o : list) out.push_back(o->id());
    return out;
}

VolleyResult Game::volley(int uid, P target) {
    VolleyResult r;
    const Unit* u = unit(uid);
    if (over || !u || u->owner() != current) return r;
    const int owner = u->owner();
    const std::vector<int> ids = squad(*u);
    r.squad = static_cast<int>(ids.size());
    const Unit& kind = unitKind(u->type());
    // (`u` may be destroyed on the way, so its kind and owner are kept.)
    auto isFoe = [&](const Unit& o) { return o.owner() != owner && kind.canTarget(o) && canSee(owner, o); };
    auto enemyThere = [&] {
        bool any = false;
        units.eachAt(target, [&](const Unit& o) { any = any || isFoe(o); });
        return any;
    };
    for (int id : ids) {
        if (over || !enemyThere()) break;
        const Unit* m = unit(id);
        if (!m || attackSpot(*m, target) == kNoPos) continue;  // cannot reach it (melee units need a free tile beside it)
        const size_t first = events.size();
        if (!attack(id, target)) continue;
        ++r.shots;
        for (size_t k = first; k < events.size(); ++k) {
            const GameEvent& e = events[k];
            if (e.kind == Ev::Attack) {
                r.dmg += e.a;
                r.taken += e.b;
            } else if (e.kind == Ev::Destroyed) {
                if (e.player == owner) ++r.lost;
                else ++r.destroyed;
            }
        }
    }
    units.eachAt(target, [&](const Unit& o) {
        if (!isFoe(o)) return;
        ++r.left;
        r.hpLeft = std::max(r.hpLeft, o.hp());
    });
    return r;
}

Game Game::sandbox(P around) const {
    // Everything combat reads. The message log and units too far away to matter are left out.
    Game s;
    s.settings = settings;
    s.map = map;
    s.players = players;
    for (const Unit* u : units.near(around, 48)) s.units.add(u->clone());
    s.cities = cities;
    s.mines = mines;
    s.turn = turn;
    s.current = current;
    s.nextUnitId = nextUnitId;
    s.over = over;
    s.winner = winner;
    s.rng = rng;
    return s;
}

VolleyResult Game::previewVolley(int uid, P target) const {
    Game s = sandbox(target);
    return s.volley(uid, target);
}

void Game::removeUnit(int uid) {
    const Unit* u = unit(uid);
    if (!u) return;
    GameEvent e;
    e.kind = Ev::Destroyed;
    e.player = u->owner();
    e.unit = u->id();
    e.other = u->type();
    e.to = u->pos();
    events.push_back(e);
    units.remove(uid);
}

void Game::eliminate(int pid, int by) {
    Player& p = player(pid);
    if (!p.alive) return;
    p.alive = false;
    p.eliminatedTurn = turn;
    units.removeIf([&](const Unit& u) { return u.isOwnedBy(pid); });
    GameEvent e;
    e.kind = Ev::Eliminated;
    e.player = pid;
    e.a = by;
    events.push_back(e);
    addMessage(-1, MsgKind::City, "The " + p.empire + " has fallen to the " + player(by).empire + "!");
    checkVictory();
}

}  // namespace im
