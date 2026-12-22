#include "game/Game.hpp"

#include "game/Combat.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <tuple>

namespace im {

namespace {

const char* kPrefixes[] = {"Ash",  "Bel",  "Cor",  "Dun",  "Eld",   "Fen",   "Gar",  "Hal",  "Kel",  "Lor",  "Mar",
                           "Nor",  "Os",   "Pel",  "Quar", "Rav",   "Sol",   "Tor",  "Ulm",  "Vor",  "Wex",  "Yar",
                           "Zan",  "Bram", "Cal",  "Drak", "Ember", "Frost", "Glen", "Hart", "Iver", "Jun",  "Kest",
                           "Lynd", "Mor",  "Ner",  "Orr",  "Pyr",   "Rhun",  "Sten", "Tam",  "Vey",  "Wyr",  "Brin"};
const char* kSuffixes[] = {"ford", "holm",  "gate", "reach", "spire",  "wick", "haven", "stead",
                           "mark", "fall",  "crest", "moor", "burg",   "port", "dale",  "ridge",
                           "forge", "watch", "ton",  "mere", "hollow", "field", "rock", "bridge"};

const char* kLeaders[kMaxPlayers] = {"Chancellor Varn", "Marshal Okoye", "Doge Albrecht", "Regent Sura",
                                     "Prefect Tamsin",  "Warden Kesh",   "Archon Delia",  "General Ruiz"};

std::string article(const std::string& word) {
    return !word.empty() && std::string("AEIOUaeiou").find(word[0]) != std::string::npos ? "an" : "a";
}

}  // namespace

std::vector<P> MoveMap::path(const Map& m, P dest) const {
    std::vector<P> out;
    if (!m.inBounds(dest) || cost[static_cast<size_t>(m.index(dest))] < 0) return out;
    for (int i = m.index(dest); i >= 0; i = parent[static_cast<size_t>(i)]) out.push_back(m.pos(i));
    std::reverse(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------- setup

bool Game::newGame(const GameSettings& s) {
    settings = s;
    settings.numPlayers = std::clamp(settings.numPlayers, 2, 6);
    settings.numHumans = std::clamp(settings.numHumans, 0, settings.numPlayers);
    rng.reseed(s.seed ^ 0x5EEDull);
    players.clear();
    units.clear();
    cities.clear();
    log.clear();
    events.clear();
    turn = 1;
    current = 0;
    nextUnitId = 1;
    over = false;
    winner = -1;
    overReason.clear();

    const MapGenResult gen = generateMap(map, settings.mapW, settings.mapH, settings.numPlayers, s.seed);
    if (!gen.ok) return false;

    // Colours: humans first with their picks, computer players take the rest.
    std::vector<int> colors(static_cast<size_t>(settings.numPlayers), -1);
    std::vector<bool> taken(kMaxPlayers, false);
    for (int i = 0; i < settings.numHumans; ++i) {
        const int want = i < static_cast<int>(s.humanColors.size()) ? s.humanColors[static_cast<size_t>(i)] : -1;
        if (want >= 0 && want < kMaxPlayers && !taken[static_cast<size_t>(want)]) {
            colors[static_cast<size_t>(i)] = want;
            taken[static_cast<size_t>(want)] = true;
        }
    }
    for (int i = 0; i < settings.numPlayers; ++i) {
        if (colors[static_cast<size_t>(i)] >= 0) continue;
        int c = 0;
        while (taken[static_cast<size_t>(c)]) ++c;
        colors[static_cast<size_t>(i)] = c;
        taken[static_cast<size_t>(c)] = true;
    }
    for (int i = 0; i < settings.numPlayers; ++i) {
        Player p;
        p.id = i;
        p.color = colors[static_cast<size_t>(i)];
        p.human = i < settings.numHumans;
        p.empire = empireName(p.color);
        p.name = p.human && i < static_cast<int>(s.humanNames.size()) ? s.humanNames[static_cast<size_t>(i)] : kLeaders[p.color];
        p.money = (!p.human && settings.difficulty == Difficulty::Hard) ? 60 : 30;
        for (int t = 0; t < U_Count; ++t) p.unlocked[static_cast<size_t>(t)] = unitKind(t).researchCost() == 0;
        players.push_back(p);
    }

    for (const CitySite& site : gen.cities) {
        City c(static_cast<int>(cities.size()), makeCityName(), site.pos, site.size);
        if (site.player >= 0) c.foundCapital(site.player);
        cities.push_back(c);
    }
    rebuildDerived();

    // Starting army: infantry in the capital, another beside it, and a jeep.
    for (const City& c : cities) {
        if (!c.isCapital()) continue;
        auto place = [&](int type, P at) { units.add(UnitCatalog::instance().create(type, nextUnitId++, c.owner(), at)); };
        place(U_Infantry, c.pos());
        int placed = 0;
        for (P d : kDirs4) {
            const P q = c.pos() + d;
            if (placed >= 2) break;
            const int type = placed == 0 ? U_Infantry : U_Recon;
            if (map.moveCost(q, unitKind(type).moveClass()) >= kImpassable || unitAt(q) || cityAt(q)) continue;
            place(type, q);
            ++placed;
        }
    }
    for (Player& p : players) pickResearch(p);
    addMessage(-1, MsgKind::Info, "Claim the neutral cities: walk any unit into one. Each city pays tax every turn.");
    startTurn();
    return true;
}

std::string Game::makeCityName() {
    constexpr int np = static_cast<int>(sizeof(kPrefixes) / sizeof(kPrefixes[0]));
    constexpr int ns = static_cast<int>(sizeof(kSuffixes) / sizeof(kSuffixes[0]));
    for (int tries = 0; tries < 300; ++tries) {
        std::string n = std::string(kPrefixes[rng.range(0, np - 1)]) + kSuffixes[rng.range(0, ns - 1)];
        bool clash = false;
        for (const City& c : cities)
            if (c.name() == n) clash = true;
        if (!clash) return n;
    }
    return "Outpost " + std::to_string(cities.size() + 1);
}

void Game::rebuildDerived() {
    for (Tile& t : map.tiles) t.city = -1;
    for (const City& c : cities) map.at(c.pos()).city = static_cast<int16_t>(c.id());
}

// ---------------------------------------------------------------- lookups

Unit* Game::unit(int id) { return units.find(id); }
const Unit* Game::unit(int id) const { return units.find(id); }

Unit* Game::unitAt(P p) {
    Unit* best = nullptr;
    for (Unit& u : units)
        if (u.pos() == p && (!best || u.holdStrength() > best->holdStrength())) best = &u;
    return best;
}
const Unit* Game::unitAt(P p) const { return const_cast<Game*>(this)->unitAt(p); }

std::vector<int> Game::unitsAt(P p) const {
    std::vector<const Unit*> here;
    for (const Unit& u : units)
        if (u.pos() == p) here.push_back(&u);
    std::stable_sort(here.begin(), here.end(), [](const Unit* a, const Unit* b) { return a->holdStrength() > b->holdStrength(); });
    std::vector<int> ids;
    for (const Unit* u : here) ids.push_back(u->id());
    return ids;
}

int Game::countAt(P p) const {
    int n = 0;
    for (const Unit& u : units)
        if (u.pos() == p) ++n;
    return n;
}

const Unit* Game::defenderAt(const Unit& a, P from, P target) const {
    const Unit* best = nullptr;
    AttackPreview bp;
    for (const Unit& d : units) {
        if (d.pos() != target || d.owner() == a.owner()) continue;
        const AttackPreview pv = preview(a, from, d);
        // Prefer a defender that survives, then the one left healthiest, then the one hitting back hardest.
        const auto key = [](const AttackPreview& v, const Unit& u) { return std::make_tuple(!v.kills, u.hp() - v.dmg, v.counter); };
        if (!best || key(pv, d) > key(bp, *best)) {
            best = &d;
            bp = pv;
        }
    }
    return best;
}
City* Game::city(int id) { return id >= 0 && id < static_cast<int>(cities.size()) ? &cities[static_cast<size_t>(id)] : nullptr; }
const City* Game::city(int id) const {
    return id >= 0 && id < static_cast<int>(cities.size()) ? &cities[static_cast<size_t>(id)] : nullptr;
}
City* Game::cityAt(P p) { return map.inBounds(p) ? city(map.at(p).city) : nullptr; }
const City* Game::cityAt(P p) const { return map.inBounds(p) ? city(map.at(p).city) : nullptr; }

int Game::countCities(int pid) const {
    int n = 0;
    for (const City& c : cities)
        if (c.owner() == pid) ++n;
    return n;
}
int Game::countUnits(int pid) const {
    int n = 0;
    for (const Unit& u : units)
        if (u.owner() == pid) ++n;
    return n;
}

// ---------------------------------------------------------------- movement

MoveMap Game::moveMap(const Unit& u) const {
    MoveMap mm;
    const size_t n = static_cast<size_t>(map.w * map.h);
    mm.w = map.w;
    mm.cost.assign(n, -1);
    mm.parent.assign(n, -1);
    mm.stop.assign(n, 0);
    const int start = map.index(u.pos());
    mm.cost[static_cast<size_t>(start)] = 0;
    if (u.hasMoved() || u.isDone()) return mm;
    const Unit& info = unitKind(u.type());
    // Who stands where, for quick lookups.
    std::vector<int> occ(n, -1);
    for (const Unit& o : units) occ[static_cast<size_t>(map.index(o.pos()))] = o.owner();

    using Node = std::pair<int, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    open.push({0, start});
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != mm.cost[static_cast<size_t>(i)]) continue;
        const P p = map.pos(i);
        // An unowned city stops movement: entering it claims it.
        if (i != start) {
            const City* c = cityAt(p);
            if (c && c->owner() != u.owner()) continue;
        }
        for (P dir : kDirs4) {
            const P q = p + dir;
            if (!map.inBounds(q)) continue;
            const size_t qi = static_cast<size_t>(map.index(q));
            const int step = map.moveCost(q, info.moveClass());
            if (step >= kImpassable || d + step > info.moves()) continue;
            if (occ[qi] >= 0 && occ[qi] != u.owner()) continue;  // enemies block the way
            if (mm.cost[qi] >= 0 && mm.cost[qi] <= d + step) continue;
            mm.cost[qi] = d + step;
            mm.parent[qi] = i;
            open.push({d + step, static_cast<int>(qi)});
        }
    }
    for (size_t i = 0; i < n; ++i) {
        if (mm.cost[i] < 0) continue;
        if (occ[i] < 0) {
            mm.stop[i] = 1;
        } else if (occ[i] == u.owner()) {
            // Your own cities hold any number of units.
            const City* c = cityAt(map.pos(static_cast<int>(i)));
            if (c && c->owner() == u.owner()) mm.stop[i] = 1;
        }
    }
    mm.stop[static_cast<size_t>(start)] = 0;
    return mm;
}

int Game::defensePct(P p) const {
    if (const City* c = cityAt(p)) return c->defensePct();
    return terrainInfo(map.at(p).terrain).defensePct;
}

std::vector<P> Game::attackTargets(const Unit& u) const { return attackTargets(u, moveMap(u)); }

std::vector<P> Game::attackTargets(const Unit& u, const MoveMap& mm) const {
    std::vector<P> out;
    if (u.isDone()) return out;
    for (const Unit& e : units) {
        if (e.owner() == u.owner()) continue;
        if (u.isRanged()) {
            if (!u.hasMoved() && u.canHit(u.pos(), e.pos())) out.push_back(e.pos());
        } else if (attackSpot(u, e.pos(), mm) != kNoPos) {
            out.push_back(e.pos());
        }
    }
    std::sort(out.begin(), out.end(), [](P a, P b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

P Game::attackSpot(const Unit& u, P target) const { return attackSpot(u, target, moveMap(u)); }

P Game::attackSpot(const Unit& u, P target, const MoveMap& mm) const {
    if (u.isDone()) return kNoPos;
    if (u.isRanged()) return (!u.hasMoved() && u.canHit(u.pos(), target)) ? u.pos() : kNoPos;
    if (u.canHit(u.pos(), target)) return u.pos();
    if (u.hasMoved()) return kNoPos;
    P best = kNoPos;
    int bestScore = -1 << 30;
    for (P dir : kDirs4) {
        const P q = target + dir;
        if (!mm.canStop(map, q)) continue;
        const City* c = cityAt(q);
        if (c && c->owner() != u.owner()) continue;  // stepping in would claim the city instead
        const int score = defensePct(q) * 10 - mm.cost[static_cast<size_t>(map.index(q))];
        if (score > bestScore) {
            bestScore = score;
            best = q;
        }
    }
    return best;
}

AttackPreview Game::preview(const Unit& a, P from, const Unit& d) const {
    AttackPreview pv;
    pv.dmg = std::min(combat::strike(a, a.hp(), d, defensePct(d.pos())), d.hp());
    pv.kills = pv.dmg >= d.hp();
    if (!pv.kills && d.canStrikeBack(d.pos(), from)) {
        pv.counter = std::min(combat::strike(d, d.hp() - pv.dmg, a, defensePct(from)), a.hp());
        pv.dies = pv.counter >= a.hp();
    }
    return pv;
}

bool Game::canAct(const Unit& u) const {
    if (u.isDone()) return false;
    if (!u.hasMoved()) return true;
    return !attackTargets(u).empty();
}

int Game::readyUnits(int pid) const {
    int n = 0;
    for (const Unit& u : units)
        if (u.owner() == pid && canAct(u)) ++n;
    return n;
}

// ---------------------------------------------------------------- actions

bool Game::move(int uid, P dest) {
    Unit* u = unit(uid);
    if (over || !u || u->owner() != current || u->isDone() || u->hasMoved()) return false;
    const MoveMap mm = moveMap(*u);
    if (!mm.canStop(map, dest)) return false;
    GameEvent e;
    e.kind = Ev::Move;
    e.player = u->owner();
    e.unit = uid;
    e.from = u->pos();
    e.to = dest;
    e.path = mm.path(map, dest);
    events.push_back(e);
    u->setPos(dest);
    u->markMoved();
    if (City* c = cityAt(dest); c && c->owner() != u->owner()) {
        u->finish();
        claimCity(*c, u->owner());
        return true;
    }
    if (!u->canFireAfterMoving() || attackTargets(*u).empty()) u->finish();
    return true;
}

bool Game::attack(int uid, P target) {
    Unit* u = unit(uid);
    if (over || !u || u->owner() != current || u->isDone()) return false;
    const Unit* top = unitAt(target);
    if (!top || top->owner() == u->owner()) return false;
    const MoveMap mm = moveMap(*u);
    const P spot = attackSpot(*u, target, mm);
    if (spot == kNoPos) return false;
    Unit* d = unit(defenderAt(*u, spot, target)->id());
    if (spot != u->pos()) {
        GameEvent e;
        e.kind = Ev::Move;
        e.player = u->owner();
        e.unit = uid;
        e.from = u->pos();
        e.to = spot;
        e.path = mm.path(map, spot);
        events.push_back(e);
        u->setPos(spot);
    }
    u->markMoved();
    u->finish();
    const AttackPreview pv = preview(*u, spot, *d);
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

    Player& ap = players[static_cast<size_t>(u->owner())];
    Player& dp = players[static_cast<size_t>(d->owner())];
    const std::string an = u->name();
    const std::string dn = d->name();
    const int aid = u->id(), did = d->id();
    d->takeDamage(pv.dmg);
    if (pv.kills) {
        u->addKill();
        ap.kills++;
        dp.losses++;
        addMessage(ap.id, MsgKind::Combat, "Our " + an + " destroyed " + article(dp.adjective()) + " " + dp.adjective() + " " + dn + ".", target);
        addMessage(dp.id, MsgKind::Bad, "Our " + dn + " was destroyed by " + article(ap.adjective()) + " " + ap.adjective() + " " + an + ".", target);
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
               "Our " + dn + " was hit by " + article(ap.adjective()) + " " + ap.adjective() + " " + an + " for " +
                   std::to_string(pv.dmg) + " HP.",
               target);
    return true;
}

std::vector<int> Game::squad(const Unit& u) const {
    std::vector<int> out;
    if (!canAct(u)) return out;
    std::vector<const Unit*> list;
    for (const Unit& o : units)
        if (o.owner() == u.owner() && o.type() == u.type() && o.pos() == u.pos() && canAct(o)) list.push_back(&o);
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
    auto enemyThere = [&] {
        const Unit* top = unitAt(target);
        return top && top->owner() != owner;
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
    for (const Unit& o : units)
        if (o.pos() == target && o.owner() != owner) {
            ++r.left;
            r.hpLeft = std::max(r.hpLeft, o.hp());
        }
    return r;
}

Game Game::sandbox() const {
    // Everything combat reads; the message log is left out, it can be long.
    Game s;
    s.settings = settings;
    s.map = map;
    s.players = players;
    s.units = units;
    s.cities = cities;
    s.turn = turn;
    s.current = current;
    s.nextUnitId = nextUnitId;
    s.over = over;
    s.winner = winner;
    s.rng = rng;
    return s;
}

VolleyResult Game::previewVolley(int uid, P target) const {
    Game s = sandbox();
    return s.volley(uid, target);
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

void Game::claimCity(City& c, int pid) {
    const int old = c.owner();
    c.setOwner(pid);
    Player& p = players[static_cast<size_t>(pid)];
    p.claimed++;
    GameEvent e;
    e.kind = Ev::Claim;
    e.player = pid;
    e.other = c.id();
    e.to = c.pos();
    e.a = old;
    events.push_back(e);
    const std::string gain = " (+" + std::to_string(c.tax()) + " credits a turn)";
    if (old == kNeutral) {
        addMessage(pid, MsgKind::Good, "We claimed " + c.name() + gain + ".", c.pos());
        for (const Player& o : players)
            if (o.id != pid) addMessage(o.id, MsgKind::City, "The " + p.empire + " claimed " + c.name() + ".", c.pos());
    } else {
        Player& op = players[static_cast<size_t>(old)];
        addMessage(pid, MsgKind::Good, "We captured " + c.name() + " from the " + op.empire + gain + "!", c.pos());
        addMessage(old, MsgKind::Bad, "The " + p.empire + " captured our city of " + c.name() + "!", c.pos());
        for (const Player& o : players)
            if (o.id != pid && o.id != old)
                addMessage(o.id, MsgKind::City, "The " + p.empire + " captured " + c.name() + " from the " + op.empire + ".", c.pos());
        if (countCities(old) == 0) eliminate(old, pid);
    }
}

void Game::eliminate(int pid, int by) {
    Player& p = players[static_cast<size_t>(pid)];
    if (!p.alive) return;
    p.alive = false;
    p.eliminatedTurn = turn;
    units.removeIf([&](const Unit& u) { return u.isOwnedBy(pid); });
    GameEvent e;
    e.kind = Ev::Eliminated;
    e.player = pid;
    e.a = by;
    events.push_back(e);
    addMessage(-1, MsgKind::City, "The " + p.empire + " has fallen to the " + players[static_cast<size_t>(by)].empire + "!");
    checkVictory();
}

// ---------------------------------------------------------------- cities

P Game::spawnTile(const City& c, int /*type*/) const {
    // New units always appear inside the city: your cities hold any number of units.
    if (const Unit* o = unitAt(c.pos()); o && o->owner() != c.owner()) return kNoPos;
    return c.pos();
}

bool Game::canRecruit(const City& c, int type, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (c.owner() < 0) return fail("Not your city.");
    const Player& p = players[static_cast<size_t>(c.owner())];
    const Unit& info = unitKind(type);
    if (!p.unlocked[static_cast<size_t>(type)]) return fail("Research it at a University first.");
    if (info.needsFactory() && !c.canRecruitVehicles()) return fail("Needs a Factory in this city.");
    if (p.money < info.cost()) return fail("Not enough credits.");
    if (spawnTile(c, type) == kNoPos) return fail("No room to place the unit.");
    return true;
}

bool Game::recruit(int cityId, int type) {
    City* c = city(cityId);
    if (over || !c || c->owner() != current || !canRecruit(*c, type)) return false;
    Player& p = players[static_cast<size_t>(c->owner())];
    p.money -= unitKind(type).cost();
    // Bought units are ready for orders at once.
    const Unit& u = units.add(UnitCatalog::instance().create(type, nextUnitId++, c->owner(), spawnTile(*c, type)));
    GameEvent e;
    e.kind = Ev::Recruit;
    e.player = c->owner();
    e.unit = u.id();
    e.other = c->id();
    e.to = u.pos();
    events.push_back(e);
    addMessage(p.id, MsgKind::City, c->name() + " recruited " + article(unitKind(type).name()) + " " + unitKind(type).name() + ". It is ready for orders.", u.pos());
    return true;
}

bool Game::canBuild(const City& c, int b, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (c.owner() < 0) return fail("Not your city.");
    if (c.has(b)) return fail("Already built.");
    if (players[static_cast<size_t>(c.owner())].money < buildingKind(b).cost()) return fail("Not enough credits.");
    return true;
}

bool Game::build(int cityId, int b) {
    City* c = city(cityId);
    if (over || !c || c->owner() != current || !canBuild(*c, b)) return false;
    const Building& building = buildingKind(b);
    players[static_cast<size_t>(c->owner())].money -= building.cost();
    c->addBuilding(building.type());
    GameEvent e;
    e.kind = Ev::Built;
    e.player = c->owner();
    e.other = c->id();
    e.to = c->pos();
    e.a = b;
    events.push_back(e);
    addMessage(c->owner(), MsgKind::City, c->name() + " built a " + building.name() + ".", c->pos());
    building.onBuilt(*this, *c);
    return true;
}

void Game::grantBreakthrough(int pid) {
    // A new University discovers one unit at once (the player picks which in the Research window),
    // then makes research points every turn.
    Player& p = players[static_cast<size_t>(pid)];
    ++p.breakthroughs;
    pickResearch(p);
    if (!p.human && p.research >= 0) useBreakthrough(p.id, p.research);
}

int Game::incomePct(const Player& p) const {
    if (p.human) return 100;
    switch (settings.difficulty) {
        case Difficulty::Easy: return 80;
        case Difficulty::Hard: return 125;
        default: return 100;
    }
}

int Game::income(int pid) const {
    int sum = 0;
    for (const City& c : cities)
        if (c.owner() == pid) sum += c.tax();
    return sum * incomePct(players[static_cast<size_t>(pid)]) / 100;
}

int Game::researchPerTurn(int pid) const {
    int sum = 0;
    for (const City& c : cities)
        if (c.owner() == pid) sum += c.research();
    return sum;
}

bool Game::canResearch(int pid, int type) const {
    const Player& p = players[static_cast<size_t>(pid)];
    const Unit& info = unitKind(type);
    if (p.unlocked[static_cast<size_t>(type)] || info.researchCost() <= 0) return false;
    return info.prerequisite() < 0 || p.unlocked[static_cast<size_t>(info.prerequisite())];
}

void Game::setResearch(int pid, int type) {
    if (pid >= 0 && pid < static_cast<int>(players.size()) && canResearch(pid, type))
        players[static_cast<size_t>(pid)].research = type;
}

void Game::pickResearch(Player& p) {
    if (p.research >= 0 && canResearch(p.id, p.research)) return;
    // When the player has not chosen, research the most generally useful unit available.
    static const int kOrder[] = {U_LightTank, U_Bazooka, U_Artillery, U_BattleTank, U_RocketLauncher, U_HeavyTank};
    p.research = -1;
    for (int t : kOrder)
        if (canResearch(p.id, t)) {
            p.research = t;
            return;
        }
    for (int t = 0; t < U_Count; ++t)
        if (canResearch(p.id, t)) {
            p.research = t;
            return;
        }
}

bool Game::useBreakthrough(int pid, int type) {
    if (pid < 0 || pid >= static_cast<int>(players.size())) return false;
    Player& p = players[static_cast<size_t>(pid)];
    if (p.breakthroughs <= 0 || !canResearch(pid, type)) return false;
    --p.breakthroughs;
    const int was = p.research;
    unlockUnit(p, type, "Your new University discovered the ");
    if (was != type && was >= 0 && canResearch(pid, was)) p.research = was;  // keep working on what was chosen
    return true;
}

void Game::unlockUnit(Player& p, int t, const std::string& how) {
    p.unlocked[static_cast<size_t>(t)] = true;
    p.research = -1;
    GameEvent e;
    e.kind = Ev::Unlocked;
    e.player = p.id;
    e.other = t;
    events.push_back(e);
    pickResearch(p);
    addMessage(p.id, MsgKind::Research,
               how + unitKind(t).name() + "! Recruit it in a city" + (unitKind(t).needsFactory() ? " with a Factory." : ".") +
                   (p.research >= 0 ? std::string(" Next research: ") + unitKind(p.research).name() + " (R to change)." : ""));
}

void Game::advanceResearch(Player& p) {
    pickResearch(p);
    while (p.research >= 0 && p.rp >= unitKind(p.research).researchCost()) {
        const int t = p.research;
        p.rp -= unitKind(t).researchCost();
        unlockUnit(p, t, "New unit: the ");
    }
    if (p.research < 0 && p.rp > 0) {
        // Nothing left to learn: the universities earn money instead.
        p.money += p.rp;
        p.rp = 0;
    }
}

// ---------------------------------------------------------------- turns

void Game::endTurn() {
    if (over) return;
    const int n = static_cast<int>(players.size());
    int next = current;
    for (int k = 0; k < n; ++k) {
        next = (next + 1) % n;
        if (players[static_cast<size_t>(next)].alive) break;
    }
    if (next <= current) {
        ++turn;
        if (settings.turnLimit > 0 && turn > settings.turnLimit) {
            finishByScore("The final turn has passed.");
            return;
        }
    }
    current = next;
    startTurn();
}

void Game::startTurn() {
    Player& p = players[static_cast<size_t>(current)];
    for (Unit& u : units) {
        if (!u.isOwnedBy(current)) continue;
        u.readyForTurn();
        if (const City* c = cityAt(u.pos()); c && c->isOwnedBy(current)) u.heal(c->healPerTurn());
    }
    const int inc = income(current);
    p.money += inc;
    for (; p.breakthroughs > 0; --p.breakthroughs) {
        pickResearch(p);
        if (p.research < 0) break;
        unlockUnit(p, p.research, "Your new University finished the ");
    }
    p.breakthroughs = 0;
    p.rp += researchPerTurn(current);
    advanceResearch(p);
    GameEvent e;
    e.kind = Ev::TurnStart;
    e.player = current;
    e.a = inc;
    events.push_back(e);
}

void Game::checkVictory() {
    if (over) return;
    int alive = 0, last = -1;
    bool humanAlive = false, anyHuman = false;
    for (const Player& p : players) {
        if (p.human) anyHuman = true;
        if (!p.alive) continue;
        ++alive;
        last = p.id;
        if (p.human) humanAlive = true;
    }
    if (alive <= 1) {
        over = true;
        winner = last;
        overReason = last >= 0 ? "The " + players[static_cast<size_t>(last)].empire + " rules the land." : "No one is left.";
        GameEvent e;
        e.kind = Ev::GameOver;
        e.player = winner;
        events.push_back(e);
        return;
    }
    if (anyHuman && !humanAlive) finishByScore("Every player's empire has fallen.");
}

void Game::finishByScore(const std::string& reason) {
    over = true;
    winner = -1;
    int best = -1;
    for (const Player& p : players) {
        if (!p.alive) continue;
        const int s = computeScore(p.id);
        if (s > best) {
            best = s;
            winner = p.id;
        }
    }
    overReason = reason;
    GameEvent e;
    e.kind = Ev::GameOver;
    e.player = winner;
    events.push_back(e);
}

int Game::computeScore(int pid) const {
    const Player& p = players[static_cast<size_t>(pid)];
    int s = p.kills * 2;
    for (const City& c : cities) {
        if (c.owner() != pid) continue;
        s += 10 + 5 * c.size() + 5 * c.buildingCount();
    }
    for (const Unit& u : units)
        if (u.isOwnedBy(pid)) s += u.cost() / 10;
    for (int t = 0; t < U_Count; ++t)
        if (p.unlocked[static_cast<size_t>(t)] && unitKind(t).researchCost() > 0) s += 5;
    if (over && winner == pid) s += 100;
    return s;
}

void Game::addMessage(int pid, MsgKind kind, std::string text, P where) {
    if (pid >= static_cast<int>(players.size())) return;
    if (pid >= 0 && !players[static_cast<size_t>(pid)].human) return;
    log.push_back({turn, pid, kind, std::move(text), where});
    if (log.size() > 500) log.erase(log.begin(), log.begin() + 100);
}

}  // namespace im
