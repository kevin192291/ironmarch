#include "Ai.hpp"

#include <algorithm>
#include <queue>
#include <set>

namespace im {

namespace {

// Units already heading for a neutral city this turn, so two units don't chase the same one.
struct Plan {
    const Game* game = nullptr;
    int pid = -1;
    int turn = -1;
    std::set<int> cityTargets;
    bool bought = false;  // purchases done this turn (new units then get to act)
};
Plan g_plan;

// Movement cost from every tile to the goals for one movement class, ignoring units.
std::vector<int> distanceTo(const Game& g, MoveClass mc, const std::vector<P>& goals) {
    const Map& m = g.map;
    std::vector<int> dist(static_cast<size_t>(m.w * m.h), 1 << 29);
    using Node = std::pair<int, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    for (P p : goals) {
        dist[static_cast<size_t>(m.index(p))] = 0;
        open.push({0, m.index(p)});
    }
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != dist[static_cast<size_t>(i)]) continue;
        const P p = m.pos(i);
        const int enter = m.moveCost(p, mc);  // cost of stepping onto p from a neighbour
        if (enter >= kImpassable) continue;
        for (P dir : kDirs4) {
            const P q = p + dir;
            if (!m.inBounds(q) || m.moveCost(q, mc) >= kImpassable) continue;
            const size_t qi = static_cast<size_t>(m.index(q));
            if (d + enter < dist[qi]) {
                dist[qi] = d + enter;
                open.push({d + enter, static_cast<int>(qi)});
            }
        }
    }
    return dist;
}

class Brain {
public:
    Brain(Game& game, int pid) : g(game), me(pid), pl(game.players[static_cast<size_t>(pid)]) {
        if (g_plan.game != &g || g_plan.pid != pid || g_plan.turn != g.turn) {
            g_plan = Plan{&g, pid, g.turn, {}, false};
        }
        // Rough threat: how hard enemies could hit each tile next turn.
        threat.assign(static_cast<size_t>(g.map.w * g.map.h), 0);
        for (const Unit& e : g.units) {
            if (e.owner == me) continue;
            const UnitInfo& info = unitInfo(e.type);
            const int reach = info.maxRange > 1 ? info.maxRange : info.moves + 1;
            const int power = info.attack * e.hp / kMaxHp;
            for (int y = std::max(0, e.pos.y - reach); y <= std::min(g.map.h - 1, e.pos.y + reach); ++y)
                for (int x = std::max(0, e.pos.x - reach); x <= std::min(g.map.w - 1, e.pos.x + reach); ++x) {
                    if (info.maxRange > 1 ? !inFireRange(e.type, e.pos, {x, y}) : manhattan({x, y}, e.pos) > reach) continue;
                    int& t = threat[static_cast<size_t>(g.map.index({x, y}))];
                    t = std::max(t, power);
                }
        }
    }

    bool step() {
        if (const int uid = pickUnit(); uid >= 0) {
            actUnit(uid);
            return true;
        }
        if (!g_plan.bought) {
            purchases();
            g_plan.bought = true;  // anything recruited can act straight away
            return true;
        }
        pl.aiDoneTurn = g.turn;
        return true;
    }

private:
    Game& g;
    int me;
    Player& pl;
    std::vector<int> threat;

    int threatAt(P p) const { return threat[static_cast<size_t>(g.map.index(p))]; }

    int minAttackScore() const {
        switch (g.settings.difficulty) {
            case Difficulty::Easy: return 4;
            case Difficulty::Hard: return -3;
            default: return 0;
        }
    }

    int pickUnit() {
        int best = -1, bestPri = -1;
        for (const Unit& u : g.units) {
            if (u.owner != me || u.done) continue;
            int pri = 1;
            if (isRanged(u.type)) pri = 3;
            else if (u.moved) pri = 2;
            if (pri > bestPri) {
                bestPri = pri;
                best = u.id;
            }
        }
        return best;
    }

    void actUnit(int uid) {
        Unit* u = g.unit(uid);
        if (!u) return;
        const MoveMap mm = g.moveMap(*u);
        if (tryAttack(*u, mm)) return;
        u = g.unit(uid);
        if (!u) return;
        if (u->moved) {
            g.wait(uid);
            return;
        }
        if (tryClaim(*u, mm)) return;
        u = g.unit(uid);
        if (!u) return;
        // A lone defender of a threatened city stays put.
        if (const City* c = g.cityAt(u->pos); c && c->owner == me && threatAt(u->pos) > 0 && !isRanged(u->type)) {
            g.wait(uid);
            return;
        }
        advance(*u, mm);
    }

    bool tryAttack(const Unit& u, const MoveMap& mm) {
        const UnitInfo& ui = unitInfo(u.type);
        double bestScore = minAttackScore();
        P bestTarget = kNoPos;
        for (P t : g.attackTargets(u, mm)) {
            const P spot = g.attackSpot(u, t, mm);
            if (spot == kNoPos) continue;
            const Unit* d = g.defenderAt(u, spot, t);
            if (!d) continue;
            const AttackPreview pv = g.preview(u, spot, *d);
            const double valD = unitInfo(d->type).cost;
            const double valA = ui.cost;
            double s = pv.dmg / 10.0 * valD + (pv.kills ? valD * 0.5 : 0.0) - pv.counter / 10.0 * valA - (pv.dies ? valA * 0.6 : 0.0);
            if (const City* c = g.cityAt(t)) s += c->owner == me ? 0.0 : 8.0 + (c->hq ? 10.0 : 0.0);
            for (P dir : kDirs4)
                if (const City* c = g.cityAt(t + dir); c && c->owner == me) s += 6.0;  // it is at our gates
            s += g.defensePct(spot) / 20.0;
            if (s > bestScore) {
                bestScore = s;
                bestTarget = t;
            }
        }
        if (bestTarget == kNoPos) return false;
        return g.attack(u.id, bestTarget);
    }

    bool tryClaim(const Unit& u, const MoveMap& mm) {
        P best = kNoPos;
        int bestVal = 0;
        for (const City& c : g.cities) {
            if (c.owner == me || !mm.canStop(g.map, c.pos)) continue;
            int v = 30 + c.size * 10 + (c.owner >= 0 ? 25 : 0) + (c.hq ? 40 : 0);
            if (g_plan.cityTargets.count(c.id) && c.owner < 0) v -= 5;
            if (v > bestVal) {
                bestVal = v;
                best = c.pos;
            }
        }
        if (best == kNoPos) return false;
        return g.move(u.id, best);
    }

    void advance(const Unit& u, const MoveMap& mm) {
        const UnitInfo& ui = unitInfo(u.type);
        const std::vector<int> from = distanceTo(g, ui.mc, {u.pos});
        auto turnsTo = [&](P p) { return static_cast<double>(from[static_cast<size_t>(g.map.index(p))]) / ui.moves; };

        int neutral = 0;
        for (const City& c : g.cities)
            if (c.owner < 0) ++neutral;
        // Pick a goal: unclaimed cities first, then threatened home cities, then the enemy.
        P goal = kNoPos;
        int goalCity = -1;
        double bestCost = 1e18;
        for (const City& c : g.cities) {
            if (c.owner == me) {
                if (threatAt(c.pos) == 0 || g.unitAt(c.pos)) continue;
                const double cost = turnsTo(c.pos) - 3.0 - c.size;
                if (cost < bestCost) {
                    bestCost = cost;
                    goal = c.pos;
                    goalCity = -1;
                }
                continue;
            }
            if (from[static_cast<size_t>(g.map.index(c.pos))] >= (1 << 28)) continue;
            double cost = turnsTo(c.pos) - c.size * 0.6;
            if (c.owner < 0) {
                if (g_plan.cityTargets.count(c.id)) cost += 6.0;
            } else {
                // Enemy cities are for fighting units; scouts and infantry prefer free land while it lasts.
                cost += neutral > 0 ? 3.0 : 0.0;
                if (c.hq) cost -= 1.0;
                if (const Unit* d = g.unitAt(c.pos)) cost += unitInfo(d->type).defense * 0.15;
            }
            if (cost < bestCost) {
                bestCost = cost;
                goal = c.pos;
                goalCity = c.owner < 0 ? c.id : -1;
            }
        }
        if (goal == kNoPos) {
            // Nothing to claim: hunt the nearest enemy unit.
            for (const Unit& e : g.units) {
                if (e.owner == me) continue;
                const double cost = turnsTo(e.pos);
                if (cost < bestCost) {
                    bestCost = cost;
                    goal = e.pos;
                }
            }
        }
        if (goal == kNoPos) {
            g.wait(u.id);
            return;
        }
        if (goalCity >= 0) g_plan.cityTargets.insert(goalCity);

        const std::vector<int> to = distanceTo(g, ui.mc, {goal});
        P best = u.pos;
        double bestScore = to[static_cast<size_t>(g.map.index(u.pos))] * 10.0 + riskAt(u, u.pos);
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            if (!mm.stop[static_cast<size_t>(i)]) continue;
            const P p = g.map.pos(i);
            if (const City* c = g.cityAt(p); c && c->owner != me && p != goal) continue;
            const double s = to[static_cast<size_t>(i)] * 10.0 + riskAt(u, p) - g.defensePct(p) / 10.0 +
                             static_cast<double>(g.rng.range(0, 3)) * 0.1;
            if (s < bestScore) {
                bestScore = s;
                best = p;
            }
        }
        if (best == u.pos || !g.move(u.id, best)) g.wait(u.id);
    }

    // Expensive units avoid ending next to overwhelming enemies; cheap ones do not mind.
    double riskAt(const Unit& u, P p) const {
        const UnitInfo& ui = unitInfo(u.type);
        if (ui.cost < 30) return 0.0;
        const int t = threatAt(p);
        const double guard = ui.defense * (100 + g.defensePct(p)) / 100.0;
        return t > guard ? (t - guard) * ui.cost / 20.0 : 0.0;
    }

    // ------------------------------------------------------------ city purchases

    void purchases() {
        chooseResearch();
        buildings();
        recruitUnits();
    }

    void chooseResearch() {
        static const int order[] = {U_LightTank, U_Artillery, U_BattleTank, U_Bazooka, U_Rockets, U_HeavyTank};
        if (pl.research >= 0 && pl.rp > 0) return;  // keep going with what was started
        for (int t : order)
            if (g.canResearch(me, t)) {
                g.setResearch(me, t);
                return;
            }
    }

    City* hq() {
        for (City& c : g.cities)
            if (c.owner == me && c.hq) return &c;
        City* best = nullptr;
        for (City& c : g.cities)
            if (c.owner == me && (!best || c.size > best->size)) best = &c;
        return best;
    }

    void buildings() {
        const int ncities = g.countCities(me);
        City* home = hq();
        if (!home) return;
        auto tryBuild = [&](City& c, int b, int reserve) {
            if (!c.has[static_cast<size_t>(b)] && pl.money >= buildingInfo(b).cost + reserve) return g.build(c.id, b);
            return false;
        };
        bool anyResearchLeft = false;
        for (int t = 0; t < U_Count; ++t)
            if (!pl.unlocked[static_cast<size_t>(t)]) anyResearchLeft = true;
        if (g.turn >= 4 && anyResearchLeft && g.researchPerTurn(me) == 0) tryBuild(*home, B_University, 0);
        int factories = 0;
        for (const City& c : g.cities)
            if (c.owner == me && c.has[B_Factory]) ++factories;
        if (factories < 1 + ncities / 6) {
            City* best = nullptr;
            for (City& c : g.cities)
                if (c.owner == me && !c.has[B_Factory] && c.size >= 2 && (!best || threatAt(c.pos) > threatAt(best->pos))) best = &c;
            if (best) tryBuild(*best, B_Factory, 40);
        }
        for (City& c : g.cities) {
            if (c.owner != me) continue;
            if (threatAt(c.pos) >= 6 && c.size >= 2) tryBuild(c, B_Bunker, 30);
            if (c.size >= 3 && g.turn >= 6) tryBuild(c, B_Bank, 50);
        }
        if (g.turn >= 25) tryBuild(*home, B_Hospital, 100);
        if (ncities >= 7 && anyResearchLeft && g.researchPerTurn(me) < 10) {
            for (City& c : g.cities)
                if (c.owner == me && c.size >= 2 && !c.has[B_University] && tryBuild(c, B_University, 80)) break;
        }
    }

    void recruitUnits() {
        std::vector<City*> mine;
        for (City& c : g.cities)
            if (c.owner == me) mine.push_back(&c);
        std::sort(mine.begin(), mine.end(), [&](const City* a, const City* b) { return threatAt(a->pos) > threatAt(b->pos); });
        int neutral = 0, enemyVehicles = 0;
        for (const City& c : g.cities)
            if (c.owner < 0) ++neutral;
        for (const Unit& u : g.units)
            if (u.owner != me && isVehicle(u.type)) ++enemyVehicles;
        const int ncities = static_cast<int>(mine.size());
        int bonus = g.settings.difficulty == Difficulty::Hard ? 4 : (g.settings.difficulty == Difficulty::Easy ? -2 : 0);
        const int cap = 5 + ncities * 2 + bonus;
        int reserve = 0;
        if (g.turn >= 4 && g.researchPerTurn(me) == 0 && hq() && !hq()->has[B_University]) reserve = 60;

        // Several passes: there is no per-city limit, only money, room and the army size wanted.
        for (int pass = 0; pass < 8; ++pass) {
        bool bought = false;
        for (City* c : mine) {
            const bool threatened = threatAt(c->pos) > 0;
            if (g.countUnits(me) >= cap && !threatened) break;
            if (pl.money - reserve < 10 && !threatened) break;
            int recon = 0, ranged = 0, army = 0;
            for (const Unit& u : g.units) {
                if (u.owner != me) continue;
                ++army;
                if (u.type == U_Recon) ++recon;
                if (isRanged(u.type)) ++ranged;
            }
            const int budget = threatened ? pl.money : pl.money - reserve;
            auto ok = [&](int t) { return g.canRecruit(*c, t) && unitInfo(t).cost <= budget; };
            int pick = -1;
            if (neutral > 0 && army < ncities * 2 + 3) {
                if (ok(U_Recon) && recon < 1 + ncities / 4) pick = U_Recon;
                else if (ok(U_Infantry)) pick = U_Infantry;
            }
            if (pick < 0) {
                const int heavy[] = {U_HeavyTank, U_BattleTank, U_LightTank};
                const bool wantRanged = ranged * 4 < army && !threatened;
                if (wantRanged) {
                    if (ok(U_Rockets)) pick = U_Rockets;
                    else if (ok(U_Artillery)) pick = U_Artillery;
                }
                if (pick < 0)
                    for (int t : heavy)
                        if (ok(t)) {
                            pick = t;
                            break;
                        }
                if (pick < 0 && enemyVehicles > 2 && ok(U_Bazooka)) pick = U_Bazooka;
                if (pick < 0 && ok(U_Infantry) && (threatened || army < cap)) pick = U_Infantry;
            }
            if (pick >= 0 && g.recruit(c->id, pick)) bought = true;
        }
        if (!bought) break;
        }
    }
};

}  // namespace

bool aiStep(Game& g, int pid) {
    if (g.over || g.current != pid || pid < 0 || pid >= static_cast<int>(g.players.size())) return false;
    if (g.players[static_cast<size_t>(pid)].aiDoneTurn == g.turn) return false;
    Brain b(g, pid);
    return b.step();
}

void aiPlayTurn(Game& g, int pid) {
    for (int guard = 0; guard < 2000 && aiStep(g, pid); ++guard) {
    }
}

}  // namespace im
