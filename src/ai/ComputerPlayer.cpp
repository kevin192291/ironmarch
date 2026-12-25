#include "ai/ComputerPlayer.hpp"

#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <unordered_map>

namespace im {

namespace {

using Plan = ComputerPlayer::TurnPlan;
using Tools = ComputerPlayer::Tools;
using Node = std::pair<int, int>;
using Queue = std::priority_queue<Node, std::vector<Node>, std::greater<Node>>;

constexpr int kMineRange = 20;     // how far from its cities an empire works mines
constexpr int kHomeRange = 40;     // how far from a city its owner minds what happens
constexpr int kSearchTurns = 6;    // how many turns of movement a unit looks ahead for something to do
constexpr int kMaxRouteCost = 800; // longer routes than this are given up

// The movement cost from `start` to the tiles around it, ignoring units, nearest first. `visit(tile
// index, cost)` returns false to stop.
template <class Visit>
void searchFrom(const Map& m, MoveClass mc, P start, TileSearch& s, Visit visit) {
    s.begin(m.size());
    Queue open;
    s.set(m.index(start), 0);
    open.push({0, m.index(start)});
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != s.at(i)) continue;
        if (!visit(i, d)) return;
        const P p = m.pos(i);
        for (P dir : kDirs4) {
            const P q = p + dir;
            const int step = m.moveCost(q, mc);
            if (step >= kImpassable || d + step >= s.at(m.index(q))) continue;
            s.set(m.index(q), d + step);
            open.push({d + step, m.index(q)});
        }
    }
}

// The movement cost from the tiles around `goal` to it, nearest first.
template <class Visit>
void searchTo(const Map& m, MoveClass mc, P goal, TileSearch& s, Visit visit) {
    s.begin(m.size());
    Queue open;
    s.set(m.index(goal), 0);
    open.push({0, m.index(goal)});
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != s.at(i)) continue;
        if (!visit(i, d)) return;
        const P p = m.pos(i);
        const int enter = m.moveCost(p, mc);  // cost of stepping onto p from a neighbour
        if (enter >= kImpassable) continue;
        for (P dir : kDirs4) {
            const P q = p + dir;
            if (m.moveCost(q, mc) >= kImpassable || d + enter >= s.at(m.index(q))) continue;
            s.set(m.index(q), d + enter);
            open.push({d + enter, m.index(q)});
        }
    }
}

// How far a ground unit gets in a turn over open ground, about.
int stride(const Unit& u) { return u.moves() / 2; }

// The farthest any kind of ground unit could hit in one turn.
int longestReach() {
    static const int reach = [] {
        int r = 0;
        for (int t = 0; t < U_Count; ++t)
            if (!unitKind(t).isAir()) r = std::max(r, stride(unitKind(t)) + unitKind(t).maxRange());
        return r;
    }();
    return reach;
}

class Brain {
public:
    Brain(Game& game, int pid, Tools& t) : g(game), me(pid), pl(game.players[static_cast<size_t>(pid)]), tools(t), plan(t.plan) {
        if (!tools.graph || !tools.graph->fits(g)) tools.graph = std::make_unique<CityGraph>(g);
        if (plan.game != &g || plan.pid != pid || plan.turn != g.turn) {
            plan = Plan{};
            plan.game = &g;
            plan.pid = pid;
            plan.turn = g.turn;
            std::set<int> air, free;
            for (const City& c : g.cities) {
                if (c.owner() != me) continue;
                for (const Unit* e : g.units.near(c.pos(), kHomeRange))
                    if (e->isAir() && e->owner() != me && g.canSee(me, *e)) air.insert(e->id());
                for (const CityGraph::Link& l : tools.graph->neighbours(c.id()))
                    if (g.cities[static_cast<size_t>(l.city)].isNeutral()) free.insert(l.city);
            }
            plan.enemyAir = static_cast<int>(air.size());
            plan.freeCities = static_cast<int>(free.size());
        }
    }

    bool step() {
        if (const int uid = pickUnit(); uid >= 0) {
            actUnit(uid);
            return true;
        }
        if (!plan.bought) {
            purchases();
            plan.bought = true;  // anything recruited can act straight away
            return true;
        }
        pl.aiDoneTurn = g.turn;
        return true;
    }

private:
    Game& g;
    int me;
    Player& pl;
    Tools& tools;
    Plan& plan;

    // Rough threat: how hard enemies could hit a tile next turn. Aircraft count only as something
    // to shoot down: they cannot take a city, so they never tie a garrison down.
    int threatAt(P p, bool toAircraft = false) const {
        int worst = 0;
        for (const Unit* e : g.units.near(p, longestReach())) {
            if (e->owner() == me || e->isAir() || e->isAntiAir() != toAircraft) continue;
            const int reach = e->isGun() ? e->maxRange() : stride(*e) + e->maxRange();
            if (e->isGun() ? !e->canHit(e->pos(), p) : manhattan(p, e->pos()) > reach) continue;
            worst = std::max(worst, e->attack() * e->hp() / kMaxHp);
        }
        return worst;
    }

    int minAttackScore() const {
        switch (g.settings.difficulty) {
            case Difficulty::Easy: return 4;
            case Difficulty::Hard: return -3;
            default: return 0;
        }
    }

    int pickUnit() {
        int best = -1, bestPri = -1;
        for (const Unit* o : g.units.ownedBy(me)) {
            const Unit& u = *o;
            if (u.isDone()) continue;
            int pri = 1;
            if (u.isGun()) pri = 3;
            else if (u.hasMoved()) pri = 2;
            if (pri > bestPri) {
                bestPri = pri;
                best = u.id();
            }
        }
        return best;
    }

    void actUnit(int uid) {
        Unit* u = g.unit(uid);
        if (!u) return;
        if (u->opensMines() || u->haulsFromMines()) {
            workMines(*u);
            return;
        }
        const MoveMap mm = g.moveMap(*u);
        if (tryAttack(*u, mm)) return;
        u = g.unit(uid);
        if (!u) return;
        if (u->movesLeft() <= 0) {
            g.wait(uid);
            return;
        }
        // One move in the open is enough: with the points left it still attacks or claims, no more.
        const bool settled = u->hasMoved() && !g.cityAt(u->pos());
        if (u->isAir()) {
            if (settled) g.wait(uid);
            else advanceAir(*u, mm);
            return;
        }
        if (tryClaim(*u, mm)) return;
        u = g.unit(uid);
        if (!u) return;
        if (settled) {
            g.wait(uid);
            return;
        }
        // A lone defender of a threatened city stays put.
        if (const City* c = g.cityAt(u->pos()); c && c->owner() == me && threatAt(u->pos()) > 0 && !u->isGun()) {
            g.wait(uid);
            return;
        }
        advance(*u, mm);
    }

    // A mine this empire could use, with nobody standing on it: closed ones for Bulldozers, open for Trucks.
    bool freeMine(int id, bool open) const {
        const Mine& m = g.mines[static_cast<size_t>(id)];
        return m.open == open && !g.groundUnitAt(m.pos) && !plan.mineTargets.count(id) && threatAt(m.pos) == 0;
    }

    void workMines(const Unit& u) {
        const int uid = u.id();
        if (g.openableMine(u) >= 0) {
            g.openMine(uid);
            return;
        }
        if (g.workedMine(u) || (u.hasMoved() && !g.cityAt(u.pos())) || u.movesLeft() <= 0) {
            g.wait(uid);
            return;
        }
        int found = -1;
        searchFrom(g.map, u.moveClass(), u.pos(), tools.from, [&](int i, int d) {
            if (d > 10 * u.moves()) return false;
            const int m = g.map.tiles()[static_cast<size_t>(i)].mine;
            if (m >= 0 && freeMine(m, u.haulsFromMines())) found = m;
            return found < 0;
        });
        if (found < 0) {
            g.wait(uid);
            return;
        }
        plan.mineTargets.insert(found);
        travel(u, g.moveMap(u), g.mines[static_cast<size_t>(found)].pos);
        // (Once it has arrived it has another step this turn, to open the mine.)
    }

    bool tryAttack(const Unit& u, const MoveMap& mm) {
        double bestScore = minAttackScore();
        P bestTarget = kNoPos;
        for (P t : g.attackTargets(u, mm)) {
            const P spot = g.attackSpot(u, t, mm);
            if (spot == kNoPos) continue;
            const Unit* d = g.defenderAt(u, spot, t);
            if (!d) continue;
            const AttackPreview pv = g.preview(u, spot, *d);
            const double valD = d->cost();
            const double valA = u.cost();
            double s = pv.dmg / 10.0 * valD + (pv.kills ? valD * 0.5 : 0.0) - pv.counter / 10.0 * valA - (pv.dies ? valA * 0.6 : 0.0);
            if (const City* c = g.cityAt(t)) s += c->owner() == me ? 0.0 : 8.0 + (c->isCapital() ? 10.0 : 0.0);
            for (P dir : kDirs4)
                if (const City* c = g.cityAt(t + dir); c && c->owner() == me) s += 6.0;  // it is at our gates
            s += g.defensePct(u, spot) / 20.0;
            if (u.isAir()) s -= riskAt(u, spot) * 0.5;
            if (s > bestScore) {
                bestScore = s;
                bestTarget = t;
            }
        }
        if (bestTarget == kNoPos) return false;
        return g.attack(u.id(), bestTarget);
    }

    bool tryClaim(const Unit& u, const MoveMap& mm) {
        P best = kNoPos;
        int bestVal = 0;
        for (const City& c : g.cities) {
            if (c.owner() == me || !mm.canStop(c.pos())) continue;
            int v = 30 + c.size() * 10 + (c.owner() >= 0 ? 25 : 0) + (c.isCapital() ? 40 : 0);
            if (plan.cityTargets.count(c.id()) && c.owner() < 0) v -= 5;
            if (v > bestVal) {
                bestVal = v;
                best = c.pos();
            }
        }
        if (best == kNoPos) return false;
        return g.move(u.id(), best);
    }

    // Aircraft: towards the nearest target, keeping clear of AA; home to heal when badly hurt.
    void advanceAir(const Unit& u, const MoveMap& mm) {
        P goal = kNoPos;
        int nearest = 1 << 30;
        auto consider = [&](P p) {
            if (const int d = manhattan(u.pos(), p); d < nearest) {
                nearest = d;
                goal = p;
            }
        };
        if (u.hp() > 4) {
            for (const Unit* e : g.units.near(u.pos(), 2 * kHomeRange))
                if (g.isEnemyTarget(u, *e)) consider(e->pos());
            if (goal == kNoPos)  // nobody about: on to the nearest rival's city
                for (const City& c : g.cities)
                    if (c.owner() != me && !c.isNeutral()) consider(c.pos());
        }
        if (goal == kNoPos)
            for (const City& c : g.cities)
                if (c.owner() == me) consider(c.pos());
        if (goal == kNoPos) {
            g.wait(u.id());
            return;
        }
        P best = u.pos();
        double bestScore = manhattan(best, goal) * 10.0 + riskAt(u, best) * 5.0;
        for (P p : mm.stops()) {
            const double s = manhattan(p, goal) * 10.0 + riskAt(u, p) * 5.0;
            if (s < bestScore) {
                bestScore = s;
                best = p;
            }
        }
        if (best == u.pos() || !g.move(u.id(), best)) g.wait(u.id());
    }

    void advance(const Unit& u, const MoveMap& mm) {
        // Look around for a goal: unclaimed cities first, then threatened home cities, then the enemy.
        P goal = kNoPos;
        int goalCity = -1;
        double bestCost = 1e18;
        auto weigh = [&](const City& c, double turns) {
            double cost = turns - c.size() * 0.6;
            if (c.owner() == me) {
                if (threatAt(c.pos()) == 0 || g.groundUnitAt(c.pos())) return;
                cost = turns - 3.0 - c.size();
            } else if (c.owner() < 0) {
                if (plan.cityTargets.count(c.id())) cost += 6.0;
            } else {
                // Enemy cities are for fighting units; scouts and infantry prefer free land while it lasts.
                cost += plan.freeCities > 0 ? 3.0 : 0.0;
                if (c.isCapital()) cost -= 1.0;
                if (const Unit* d = g.groundUnitAt(c.pos())) cost += d->defense() * 0.15;
            }
            if (cost < bestCost) {
                bestCost = cost;
                goal = c.pos();
                goalCity = c.owner() < 0 ? c.id() : -1;
            }
        };
        constexpr double kBestBonus = 7.0;  // the most weigh() takes off: a city further than this cannot win
        const int range = kSearchTurns * u.moves();
        searchFrom(g.map, u.moveClass(), u.pos(), tools.from, [&](int i, int d) {
            const double turns = static_cast<double>(d) / u.moves();
            if (d > range || turns - kBestBonus > bestCost) return false;
            if (const int c = g.map.tiles()[static_cast<size_t>(i)].city; c >= 0) weigh(g.cities[static_cast<size_t>(c)], turns);
            return true;
        });
        if (u.isAntiAir() && plan.enemyAir > 0) {
            // AA Tanks go after aircraft first.
            double nearest = 1e18;
            for (const Unit* e : g.units.near(u.pos(), range)) {
                const int d = tools.from.at(g.map.index(e->pos()));
                if (!g.isEnemyTarget(u, *e) || d >= TileSearch::kFar || d >= nearest) continue;
                nearest = d;
                goal = e->pos();
                goalCity = -1;
            }
        }
        if (goal == kNoPos) goal = nextStop(u, goalCity);
        if (goal == kNoPos) {
            g.wait(u.id());
            return;
        }
        if (goalCity >= 0) plan.cityTargets.insert(goalCity);
        travel(u, mm, goal);
    }

    // As far towards `goal` as it gets this turn, minding cover and danger; waits if there is no way.
    void travel(const Unit& u, const MoveMap& mm, P goal) {
        // The way there, worked out from the goal back to the unit and everywhere it could stop instead.
        const int here = g.map.index(u.pos());
        int limit = kMaxRouteCost;
        searchTo(g.map, u.moveClass(), goal, tools.to, [&](int i, int d) {
            if (i == here) limit = d + u.moves();
            return d <= limit;
        });
        if (tools.to.at(here) >= TileSearch::kFar) {
            g.wait(u.id());
            return;
        }
        P best = u.pos();
        double bestScore = tools.to.at(here) * 5.0 + riskAt(u, u.pos());
        for (P p : mm.stops()) {
            if (const City* c = g.cityAt(p); c && c->owner() != me && p != goal) continue;
            const double jitter = static_cast<double>(g.rng.range(0, 3)) * 0.1;
            const int left = tools.to.at(g.map.index(p));
            if (left >= TileSearch::kFar || left * 5.0 - 6.0 >= bestScore) continue;  // (cover is worth 5 at most)
            const double s = left * 5.0 + riskAt(u, p) - g.defensePct(p) / 10.0 + jitter;
            if (s < bestScore) {
                bestScore = s;
                best = p;
            }
        }
        if (best == u.pos() || !g.move(u.id(), best)) g.wait(u.id());
    }

    // Nothing to do nearby: from city to city towards the nearest one that is not ours. Returns the
    // farthest city on the way that the unit knows the way to.
    P nextStop(const Unit& u, int& goalCity) {
        const CityGraph& graph = *tools.graph;
        const int start = graph.cityNear(g, u.pos());
        if (start < 0) return kNoPos;
        TileSearch& s = tools.journey;
        s.begin(static_cast<int>(g.cities.size()));
        std::unordered_map<int, int> cameFrom;
        Queue open;
        s.set(start, 0);
        open.push({0, start});
        int found = -1, bestCost = TileSearch::kFar;
        while (!open.empty()) {
            const auto [d, c] = open.top();
            open.pop();
            if (d != s.at(c)) continue;
            if (d >= bestCost) break;
            const City& city = g.cities[static_cast<size_t>(c)];
            if (city.owner() != me) {
                const int cost = d + (city.isNeutral() && plan.cityTargets.count(c) ? 6 * u.moves() : 0);
                if (cost < bestCost) {
                    bestCost = cost;
                    found = c;
                }
                continue;  // no way through before it is taken
            }
            for (const CityGraph::Link& l : graph.neighbours(c)) {
                if (d + l.cost >= s.at(l.city)) continue;
                s.set(l.city, d + l.cost);
                cameFrom[l.city] = c;
                open.push({d + l.cost, l.city});
            }
        }
        if (found < 0) return kNoPos;
        if (g.cities[static_cast<size_t>(found)].isNeutral()) goalCity = found;
        int stop = found;
        while (stop != start) {
            const int before = cameFrom.at(stop);
            const P p = g.cities[static_cast<size_t>(stop)].pos();
            if (tools.from.at(g.map.index(p)) < TileSearch::kFar || before == start) break;
            stop = before;
        }
        return g.cities[static_cast<size_t>(stop)].pos();
    }

    // Expensive units avoid ending next to overwhelming enemies; cheap ones do not mind.
    double riskAt(const Unit& u, P p) const {
        if (u.cost() < 30) return 0.0;
        const int t = threatAt(p, u.isAir());
        const double guard = u.defense() * (100 + g.defensePct(u, p)) / 100.0;
        return t > guard ? (t - guard) * u.cost() / 20.0 : 0.0;
    }

    // ------------------------------------------------------------ city purchases

    void purchases() {
        chooseResearch();
        buildings();
        recruitWorkers();
        improveMines();
        recruitUnits();
    }

    // A Bulldozer while there are mines to open near its cities, and a Truck for each open one.
    void recruitWorkers() {
        if (g.turn < 3 || g.mines.empty()) return;
        std::vector<const City*> mine;
        for (const City& c : g.cities)
            if (c.owner() == me) mine.push_back(&c);
        int trucks = 0, dozers = 0;  // without a job yet
        int workers = 0;
        for (const Unit* u : g.units.ownedBy(me)) {
            if (u->opensMines() || u->haulsFromMines()) ++workers;
            if (u->opensMines()) ++dozers;
            if (u->haulsFromMines() && !g.workedMine(*u)) ++trucks;
        }
        int closed = 0, open = 0;
        const City* site = nullptr;  // the Factory nearest to any of them
        int nearest = kMineRange + 1;
        plan.mineTargets.clear();
        for (size_t i = 0; i < g.mines.size(); ++i) {
            const P p = g.mines[i].pos;
            int d = kMineRange + 1;
            const City* from = nullptr;
            for (const City* c : mine) {
                if (!c->canRecruitVehicles() || manhattan(c->pos(), p) >= d) continue;
                d = manhattan(c->pos(), p);
                from = c;
            }
            if (!from || tools.graph->cityNear(g, p) < 0) continue;
            const int id = static_cast<int>(i);
            if (freeMine(id, false)) ++closed;
            else if (freeMine(id, true)) ++open;
            else continue;
            if (d < nearest) {
                nearest = d;
                site = from;
            }
        }
        if (!site || threatAt(site->pos()) > 0) return;
        const auto buy = [&](UnitRole role) {
            const int type = bestOf(role, *site, pl.money);
            return type >= 0 && g.recruit(site->id(), type);
        };
        const int most = 3 + static_cast<int>(mine.size()) / 3;
        for (; trucks < open && workers < most && buy(UnitRole::Hauler); ++trucks, ++workers) {
        }
        if (closed > 0 && workers < most && dozers < 1 + static_cast<int>(mine.size()) / 10) buy(UnitRole::MineOpener);
    }

    // A factory at a mine that will earn its price back twice over, when there is money to spare.
    void improveMines() {
        const int turnsLeft = g.settings.turnLimit > 0 ? g.settings.turnLimit - g.turn : 100;
        for (const Unit* u : g.units.ownedBy(me)) {
            if (pl.money < 2 * kMineFactoryCost) return;
            const Mine* m = g.workedMine(*u);
            if (!m || m->factory || threatAt(m->pos) > 0) continue;
            if ((m->yieldWithFactory() - m->yield()) * turnsLeft >= 2 * kMineFactoryCost) g.buildMineFactory(g.map.at(m->pos).mine);
        }
    }

    // The dearest unit for this job that the city can recruit within the budget, or -1.
    int bestOf(UnitRole role, const City& c, int budget) const {
        int best = -1;
        for (int t = 0; t < U_Count; ++t) {
            const Unit& kind = unitKind(t);
            if (kind.role() != role || kind.cost() > budget || !g.canRecruit(c, t)) continue;
            if (best < 0 || kind.cost() > unitKind(best).cost()) best = t;
        }
        return best;
    }

    // Has this empire discovered any unit for the job?
    static bool knowsAny(const Player& p, UnitRole role) {
        for (int t = 0; t < U_Count; ++t)
            if (unitKind(t).role() == role && p.knows(t)) return true;
        return false;
    }

    void chooseResearch() {
        static const int order[] = {U_LightTank,  U_Artillery, U_Drone,     U_BattleTank, U_LightJet, U_Bazooka,       U_RocketLauncher,
                                    U_Helicopter, U_StrikeJet, U_HeavyTank, U_AATank,     U_Warthog,  U_StealthBomber};
        if (plan.enemyAir > 0 && g.player(me).canResearch(U_AATank)) {  // nothing else can stop aircraft
            g.setResearch(me, U_AATank);
            return;
        }
        if (pl.research >= 0 && pl.rp > 0) return;  // keep going with what was started
        for (int t : order)
            if (g.player(me).canResearch(t)) {
                g.setResearch(me, t);
                return;
            }
    }

    City* hq() {
        for (City& c : g.cities)
            if (c.owner() == me && c.isCapital()) return &c;
        City* best = nullptr;
        for (City& c : g.cities)
            if (c.owner() == me && (!best || c.size() > best->size())) best = &c;
        return best;
    }

    void buildings() {
        const int ncities = g.countCities(me);
        City* home = hq();
        if (!home) return;
        auto tryBuild = [&](City& c, int b, int reserve) {
            if (!c.has(static_cast<size_t>(b)) && pl.money >= buildingKind(b).cost() + reserve) return g.build(c.id(), b);
            return false;
        };
        bool anyResearchLeft = false;
        for (int t = 0; t < U_Count; ++t)
            if (!pl.knows(t)) anyResearchLeft = true;
        if (g.turn >= 4 && anyResearchLeft && g.researchPerTurn(me) == 0) tryBuild(*home, B_University, 0);
        int factories = 0;
        for (const City& c : g.cities)
            if (c.owner() == me && c.has(B_Factory)) ++factories;
        if (factories < 1 + ncities / 6) {
            City* best = nullptr;
            for (City& c : g.cities)
                if (c.owner() == me && !c.has(B_Factory) && c.size() >= 2 && (!best || threatAt(c.pos()) > threatAt(best->pos()))) best = &c;
            if (best) tryBuild(*best, B_Factory, 40);
        }
        for (City& c : g.cities) {
            if (c.owner() != me) continue;
            if (threatAt(c.pos()) >= 6 && c.size() >= 2) tryBuild(c, B_Bunker, 30);
            if (c.size() >= 3 && g.turn >= 6) tryBuild(c, B_Bank, 50);
        }
        if (g.turn >= 25) tryBuild(*home, B_Hospital, 100);
        const auto knowsStealth = [](const Player& p) {
            for (int t = 0; t < U_Count; ++t)
                if (unitKind(t).isStealth() && p.knows(t)) return true;
            return false;
        };
        // Once a rival has discovered stealth aircraft, AA Tanks need a Radar to see it.
        const bool stealthAbout = std::any_of(g.players.begin(), g.players.end(),
                                              [&](const Player& p) { return p.id != me && p.alive && knowsStealth(p); });
        if (stealthAbout && knowsAny(pl, UnitRole::AntiAir)) tryBuild(*home, B_Radar, 60);
        if (ncities >= 7 && anyResearchLeft && g.researchPerTurn(me) < 10) {
            for (City& c : g.cities)
                if (c.owner() == me && c.size() >= 2 && !c.has(B_University) && tryBuild(c, B_University, 80)) break;
        }
    }

    void recruitUnits() {
        std::vector<City*> mine;
        for (City& c : g.cities)
            if (c.owner() == me) mine.push_back(&c);
        std::map<const City*, int> threat;
        for (const City* c : mine) threat[c] = threatAt(c->pos());
        std::stable_sort(mine.begin(), mine.end(), [&](const City* a, const City* b) { return threat[a] > threat[b]; });
        const int neutral = plan.freeCities;
        std::set<int> tanks;  // enemy vehicles around our cities
        for (const City* c : mine) {
            if (tanks.size() > 2) break;
            for (const Unit* u : g.units.near(c->pos(), kHomeRange))
                if (u->owner() != me && u->isVehicle()) tanks.insert(u->id());
        }
        const size_t enemyVehicles = tanks.size();
        const int ncities = static_cast<int>(mine.size());
        int bonus = g.settings.difficulty == Difficulty::Hard ? 4 : (g.settings.difficulty == Difficulty::Easy ? -2 : 0);
        int workers = 0;
        for (const Unit* u : g.units.ownedBy(me)) workers += u->opensMines() || u->haulsFromMines() ? 1 : 0;
        const int cap = 8 + ncities + bonus + workers;
        int reserve = 0;
        if (g.turn >= 4 && g.researchPerTurn(me) == 0 && hq() && !hq()->has(B_University)) reserve = 60;

        // Several passes: there is no per-city limit, only money, room and the army size wanted.
        for (int pass = 0; pass < 8; ++pass) {
        bool bought = false;
        for (City* c : mine) {
            const bool threatened = threat[c] > 0;
            if (g.countUnits(me) >= (threatened ? cap * 5 / 4 : cap)) break;
            if (pl.money - reserve < 10 && !threatened) break;
            int recon = 0, ranged = 0, army = 0, antiAir = 0, aircraft = 0;
            for (const Unit* o : g.units.ownedBy(me)) {
                const Unit& u = *o;
                if (u.opensMines() || u.haulsFromMines()) continue;
                ++army;
                if (u.role() == UnitRole::Scout) ++recon;
                if (u.isGun()) ++ranged;
                if (u.role() == UnitRole::AntiAir) ++antiAir;
                if (u.isAir()) ++aircraft;
            }
            const int budget = threatened ? pl.money : pl.money - reserve;
            int pick = -1;
            // Takes the best unit for a job, unless something was picked already.
            const auto want = [&](UnitRole role) {
                if (pick < 0) pick = bestOf(role, *c, budget);
            };
            if (neutral > 0 && army < ncities + 6) {
                if (recon < 1 + ncities / 4) want(UnitRole::Scout);
                want(UnitRole::LineInfantry);
            }
            if (antiAir < std::min(6, (plan.enemyAir + 1) / 2)) want(UnitRole::AntiAir);
            if (!threatened && aircraft * 4 < army) want(UnitRole::Aircraft);
            if (!threatened && ranged * 4 < army) want(UnitRole::Gun);
            want(UnitRole::Tank);
            if (enemyVehicles > 2) want(UnitRole::AntiTank);
            if (threatened || army < cap) want(UnitRole::LineInfantry);
            if (pick >= 0 && g.recruit(c->id(), pick)) bought = true;
        }
        if (!bought) break;
        }
    }
};

}  // namespace

void TileSearch::begin(int tiles) {
    if (stamp_.size() < static_cast<size_t>(tiles)) {
        dist_.resize(static_cast<size_t>(tiles));
        stamp_.assign(static_cast<size_t>(tiles), 0);
        now_ = 0;
    }
    if (++now_ == 0) {  // the counter came round: forget everything
        std::fill(stamp_.begin(), stamp_.end(), 0);
        now_ = 1;
    }
}

bool ComputerPlayer::step(Game& g, int pid) {
    if (g.over || g.current != pid || pid < 0 || pid >= static_cast<int>(g.players.size())) return false;
    if (g.player(pid).aiDoneTurn == g.turn) return false;
    Brain b(g, pid, tools_);
    return b.step();
}

void ComputerPlayer::playTurn(Game& g, int pid) {
    for (int guard = 0; guard < 1000000 && step(g, pid); ++guard) {
    }
}

}  // namespace im
