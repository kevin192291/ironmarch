#include "devtools/SelfTest.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

#include "ai/ComputerPlayer.hpp"
#include "game/Game.hpp"
#include "save/Save.hpp"

namespace im {

namespace {

std::string checkInvariants(const Game& g) {
    std::map<int, std::pair<int, int>> tiles;  // tile -> (owner, count)
    for (const Unit& u : g.units) {
        if (!g.map.inBounds(u.pos())) return "unit out of bounds";
        if (u.hp() < 1 || u.hp() > kMaxHp) return "bad hp";
        if (u.owner() < 0 || u.owner() >= static_cast<int>(g.players.size())) return "bad unit owner";
        if (!g.player(u.owner()).alive) return "unit of a fallen empire";
        if (u.room() < 0) return "too many units aboard a transport";
        for (const auto& passenger : u.cargo())
            if (passenger->isAir() || passenger->owner() != u.owner()) return "wrong kind of unit aboard a transport";
        if (u.isAir()) continue;  // aircraft share the sky: the rules below are about holding ground
        auto [it, fresh] = tiles.insert({g.map.index(u.pos()), {u.owner(), 0}});
        if (++it->second.second > 1) {
            // Only your own cities hold more than one unit (any number), and never mixed owners.
            const City* c = g.cityAt(u.pos());
            if (!c || c->owner() != u.owner()) return "two ground units on one tile outside their own city";
            if (it->second.first != u.owner()) return "units of two empires on one tile";
        }
        if (g.map.moveCost(u.pos(), u.moveClass()) >= kImpassable) return "unit on impassable terrain";
        if (const City* c = g.cityAt(u.pos()); c && c->owner() != u.owner()) return "unit standing in a city it does not own";
    }
    for (const City& c : g.cities) {
        if (g.map.at(c.pos()).city != c.id()) return "city index broken";
        if (c.owner() >= 0 && !g.player(c.owner()).alive) return "city owned by a fallen empire";
    }
    for (const Player& p : g.players) {
        if (p.money < 0) return "negative money";
        if (p.alive && g.countCities(p.id) == 0) return "living empire without cities";
    }
    return {};
}

// Attack together: the preview matches what happens, the volley stops once the tile is empty,
// melee squads spread around the target, and nobody else joins in.
std::string volleyRules(uint64_t seed, int& checked, bool verbose) {
    checked = 0;
    for (int round = 0; round < 2; ++round) {
        Game g;
        GameSettings s;
        s.numPlayers = 2;
        s.numHumans = 0;
        s.seed = seed;
        if (!g.newGame(s)) return "map generation";
        g.units.clear();
        g.current = 0;
        const City* cap = nullptr;
        for (const City& c : g.cities)
            if (c.owner() == 0 && c.isCapital()) cap = &c;
        if (!cap) return "no capital";
        auto place = [&](int owner, int type, P p) {
            return g.units.add(UnitCatalog::instance().create(type, g.nextUnitId++, owner, p)).id();
        };
        auto free = [&](P p) { return g.map.isLand(p) && !g.cityAt(p) && !g.unitAt(p); };
        const bool guns = round == 0;
        const int type = guns ? U_Artillery : U_LightTank;
        P target = kNoPos;
        for (int i = 0; i < g.map.w * g.map.h && target == kNoPos; ++i) {
            const P q = g.map.pos(i);
            if (!free(q)) continue;
            if (guns && unitKind(U_Artillery).canHit(cap->pos(), q)) target = q;
            if (!guns && manhattan(q, cap->pos()) == 2) {
                int room = 0;
                for (const P d : kDirs4) room += free(q + d) && g.map.moveCost(q + d, MC_Tracks) < kImpassable ? 1 : 0;
                if (room >= 3) target = q;
            }
        }
        if (target == kNoPos) continue;  // no room on this map: nothing to check
        std::vector<int> mine;
        for (int k = 0; k < 6; ++k) mine.push_back(place(0, type, cap->pos()));
        g.unit(mine[2])->takeDamage(kMaxHp - 4);  // the weakest goes last
        const int other = place(0, U_Infantry, cap->pos());  // another kind: never joins
        const int enemies = guns ? 3 : 1;
        for (int k = 0; k < enemies; ++k) place(1, U_Infantry, target);
        const std::vector<int> sq = g.squad(*g.unit(mine[0]));
        if (sq.size() != 6) return "squad should be the 6 units of one kind in the city";
        if (sq.back() != mine[2]) return "squad should go healthiest first";
        g.events.clear();
        const VolleyResult want = g.previewVolley(mine[0], target);
        if (g.events.size() != 0 || g.unit(mine[0])->isDone()) return "preview changed the game";
        const VolleyResult got = g.volley(mine[0], target);
        if (want.shots != got.shots || want.destroyed != got.destroyed || want.left != got.left || want.dmg != got.dmg ||
            want.lost != got.lost)
            return "preview does not match the volley";
        if (got.shots < 1 || got.destroyed + got.left != enemies) return "volley counts are off";
        int done = 0;
        for (int id : mine)
            if (const Unit* u = g.unit(id); !u || u->isDone()) ++done;
        if (done != got.shots) return "units that did not attack should stay ready";
        // Stopping early is right only if the rest cannot get at the target (no free tile beside it).
        if (got.left > 0)
            for (int id : mine)
                if (const Unit* u = g.unit(id); u && !u->isDone() && g.attackSpot(*u, target) != kNoPos)
                    return "volley stopped while enemies were left";
        if (g.unit(other)->isDone()) return "a unit of another kind joined the volley";
        for (int id : mine)
            if (const Unit* u = g.unit(id); u && !u->isDone() && u->pos() != cap->pos()) return "a unit that did not attack moved";
        if (const std::string err = checkInvariants(g); !guns && !err.empty()) return "after a melee volley: " + err;
        ++checked;
        if (verbose)
            std::printf("attack together, %s: %d of 6 attacked, %d of %d enemies destroyed, %d damage, %d taken\n", guns ? "guns" : "tanks", got.shots,
                        got.destroyed, enemies, got.dmg, got.taken);
    }
    return {};
}

}  // namespace

int runSelfTest(int turns, uint64_t seed, int players, int mapW, int mapH, bool verbose) {
    int volleys = 0;
    if (const std::string err = volleyRules(seed, volleys, verbose); !err.empty()) {
        std::printf("FAIL attack together: %s\n", err.c_str());
        return 1;
    }
    if (verbose) std::printf("attack together: %d of 2 cases checked\n", volleys);
    const auto t0 = std::chrono::steady_clock::now();
    Game g;
    GameSettings s;
    s.numPlayers = players;
    s.numHumans = 0;
    s.seed = seed;
    s.mapW = mapW;
    s.mapH = mapH;
    s.turnLimit = turns;
    if (!g.newGame(s)) {
        std::printf("FAIL: map generation\n");
        return 1;
    }
    if (verbose) {
        int neutral = 0;
        for (const City& c : g.cities)
            if (c.owner() < 0) ++neutral;
        std::printf("map %dx%d, %d players, %d cities (%d neutral)\n", g.map.w, g.map.h, players, static_cast<int>(g.cities.size()),
                    neutral);
    }
    ComputerPlayer ai;
    int guard = 0;
    int lastPrinted = 0;
    while (!g.over && guard++ < 100000) {
        ai.playTurn(g, g.current);
        g.events.clear();
        // (With many empires, after each round: the check looks at the whole board.)
        const bool check = players <= 8 || g.current == 0;
        if (const std::string err = check ? checkInvariants(g) : ""; !err.empty()) {
            std::printf("FAIL turn %d player %d: %s\n", g.turn, g.current, err.c_str());
            return 1;
        }
        g.endTurn();
        g.events.clear();
        if (verbose && (g.turn % 10 == 0 || g.over) && g.turn != lastPrinted) {
            lastPrinted = g.turn;
            int neutral = 0;
            for (const City& c : g.cities)
                if (c.owner() < 0) ++neutral;
            std::printf("-- turn %d (neutral cities %d)\n", g.turn, neutral);
            std::printf("   %.1fs, %zu units\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), g.units.size());
            for (const Player& p : g.players) {
                if (p.id >= 8) break;
                int unlocked = 0, buildings = 0;
                for (bool b : p.unlocked) unlocked += b ? 1 : 0;
                for (const City& c : g.cities)
                    if (c.owner() == p.id) buildings += c.buildingCount();
                std::printf("  %-17s %s cities %2d units %2d money %4d units-known %d buildings %2d kills %3d score %4d\n",
                            p.empire.c_str(), p.alive ? "alive" : "DEAD ", g.countCities(p.id), g.countUnits(p.id), p.money,
                            unlocked, buildings, p.kills, g.computeScore(p.id));
            }
        }
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    const std::string a = saveToString(g);
    Game g2;
    std::string why;
    if (!loadFromString(g2, a, &why)) {
        std::printf("FAIL load: %s\n", why.c_str());
        return 1;
    }
    const std::string b = saveToString(g2);
    if (a != b) {
        std::printf("FAIL: save/load round trip differs (%zu vs %zu bytes)\n", a.size(), b.size());
        if (const char* dump = std::getenv("IRONMARCH_DUMP")) {
            if (std::FILE* f = std::fopen((std::string(dump) + ".a").c_str(), "wb")) {
                std::fwrite(a.data(), 1, a.size(), f);
                std::fclose(f);
            }
            if (std::FILE* f = std::fopen((std::string(dump) + ".b").c_str(), "wb")) {
                std::fwrite(b.data(), 1, b.size(), f);
                std::fclose(f);
            }
        }
        return 1;
    }
    if (const char* out = std::getenv("IM_SAVE_OUT")) {
        // The final game, for comparing two builds' results byte for byte.
        if (std::FILE* f = std::fopen(out, "wb")) {
            std::fwrite(a.data(), 1, a.size(), f);
            std::fclose(f);
        }
    }
    std::printf("OK: %d turns, winner=%d (%s), %.2fs, save %zu bytes\n", g.turn, g.winner, g.overReason.c_str(), secs, a.size());
    return 0;
}

}  // namespace im
