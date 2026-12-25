// Game: starting a game. The map, the capitals and the first turn.

#include "game/Game.hpp"

#include <algorithm>
#include <cmath>

namespace im {

bool Game::newGame(const GameSettings& s) {
    MapData data;
    return generateMap(data, s.mapW, s.mapH, s.seed) && newGame(s, data);
}

bool Game::newGame(const GameSettings& s, const MapData& data) {
    settings = s;
    settings.mapW = data.map.w;
    settings.mapH = data.map.h;
    settings.numPlayers = std::max(2, settings.numPlayers);
    settings.numHumans = std::clamp(settings.numHumans, 0, settings.numPlayers);
    rng.reseed(s.seed ^ 0x5EEDull);
    players.clear();
    units.clear();
    cities.clear();
    mines.clear();
    log.clear();
    events.clear();
    turn = 1;
    current = 0;
    nextUnitId = 1;
    placing = false;
    over = false;
    winner = -1;
    overReason.clear();
    names_ = {};
    map = data.map;

    // Colours: humans first with their picks, computer players take the rest.
    std::vector<int> colors(static_cast<size_t>(settings.numPlayers), -1);
    std::vector<bool> taken(static_cast<size_t>(settings.numPlayers + kPickColors), false);
    for (int i = 0; i < settings.numHumans; ++i) {
        const int want = i < static_cast<int>(s.humanColors.size()) ? s.humanColors[static_cast<size_t>(i)] : -1;
        if (want >= 0 && want < kPickColors && !taken[static_cast<size_t>(want)]) {
            colors[static_cast<size_t>(i)] = want;
            taken[static_cast<size_t>(want)] = true;
        }
    }
    int nextColor = 0;
    for (int& c : colors) {
        if (c >= 0) continue;
        while (taken[static_cast<size_t>(nextColor)]) ++nextColor;
        c = nextColor;
        taken[static_cast<size_t>(c)] = true;
    }
    players.reserve(static_cast<size_t>(settings.numPlayers));
    for (int i = 0; i < settings.numPlayers; ++i) {
        Player p;
        p.id = i;
        p.color = colors[static_cast<size_t>(i)];
        p.human = i < settings.numHumans;
        p.empire = empireName(p.color);
        p.name = p.human && i < static_cast<int>(s.humanNames.size()) ? s.humanNames[static_cast<size_t>(i)] : leaderName(p.color);
        p.money = (!p.human && settings.difficulty == Difficulty::Hard) ? 60 : 30;
        for (int t = 0; t < U_Count; ++t) p.unlocked[static_cast<size_t>(t)] = unitKind(t).researchCost() == 0;
        players.push_back(p);
        players.back().pickResearch();
    }

    for (const CitySite& site : data.cities) {
        names_.use(site.name);
        cities.emplace_back(static_cast<int>(cities.size()), site.name, site.pos, site.size);
    }
    for (const MineSite& site : data.mines) mines.push_back({site.pos, site.kind, false, 0});
    rebuildDerived();

    if (settings.chooseBases && settings.numHumans > 0) {
        placing = true;
        return true;
    }
    placeRivals(0);
    return !over;
}

bool Game::openForBase(P p) const {
    if (!map.isLand(p) || map.at(p).terrain == Terrain::Mountains || map.at(p).mine >= 0) return false;
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2 + std::abs(dy); dx <= 2 - std::abs(dy); ++dx)
            if (cityAt(p + P{dx, dy})) return false;
    return true;
}

bool Game::canFoundBase(P p, std::string* why) const {
    auto fail = [&](const char* m) {
        if (why) *why = m;
        return false;
    };
    if (!map.isLand(p)) return fail("A base cannot stand on water.");
    if (map.at(p).terrain == Terrain::Mountains) return fail("A base cannot stand on a mountain.");
    if (map.at(p).mine >= 0) return fail("There is a mine here: build beside it.");
    if (!openForBase(p)) return fail("Too close to another city: keep 3 tiles away.");
    std::vector<P> road;
    if (!map.at(p).road && !roadToNetwork(map, p, road)) return fail("No road can reach this place.");
    return true;
}

void Game::foundCapital(int pid, P p) {
    std::vector<P> road;
    if (!map.at(p).road && roadToNetwork(map, p, road))
        for (P r : road) layRoad(map, r);
    Tile& t = map.edit(p);
    if (t.terrain != Terrain::Desert && t.terrain != Terrain::Snow) t.terrain = Terrain::Plains;
    t.road = false;
    t.city = static_cast<int32_t>(cities.size());
    cities.emplace_back(static_cast<int>(cities.size()), names_.next(rng), p, 4);
    cities.back().foundCapital(pid);

    // Starting army: infantry in the capital, another beside it, and a jeep.
    auto place = [&](int type, P at) { units.add(UnitCatalog::instance().create(type, nextUnitId++, pid, at)); };
    place(U_Infantry, p);
    int placed = 0;
    for (P d : kDirs4) {
        const P q = p + d;
        if (placed >= 2) break;
        const int type = placed == 0 ? U_Infantry : U_Recon;
        if (map.moveCost(q, unitKind(type).moveClass()) >= kImpassable || unitAt(q) || cityAt(q)) continue;
        place(type, q);
        ++placed;
    }
    for (; placed < 2; ++placed) place(placed == 0 ? U_Infantry : U_Recon, p);  // no room outside: they start in the city
}

bool Game::foundBase(P p) {
    if (!placing || !canFoundBase(p)) return false;
    foundCapital(current, p);
    if (++current >= settings.numHumans) {
        current = 0;
        placeRivals(settings.numHumans);
    }
    return true;
}

void Game::placeRivals(int from) {
    std::vector<P> capitals;
    for (const City& c : cities)
        if (c.isCapital()) capitals.push_back(c.pos());
    const int n = settings.numPlayers;
    // Each takes the best of some random places: the farthest from the capitals there are. With
    // thousands of empires the map is full anyway, so fewer are compared.
    const int looks = static_cast<int>(std::clamp(4e8 / (static_cast<double>(n) * n), 1.0, 60.0));
    int scan = 0;  // tiles before this one have no room (and never will: the map only fills up)
    int pid = from;
    for (; pid < n; ++pid) {
        P best = kNoPos;
        int far = -1;
        auto consider = [&](P p) {
            if (!openForBase(p)) return;
            int md = 1 << 20;
            if (looks > 1)
                for (P c : capitals) {
                    md = std::min(md, manhattan(p, c));
                    if (md <= far) return;
                }
            if (md > far && canFoundBase(p)) {
                far = md;
                best = p;
            }
        };
        for (int k = 0; k < looks || (best == kNoPos && k < looks + 200); ++k) consider({rng.range(2, map.w - 3), rng.range(2, map.h - 3)});
        for (; best == kNoPos && scan < map.size(); ++scan) consider(map.pos(scan));
        if (best == kNoPos) break;
        capitals.push_back(best);
        foundCapital(pid, best);
    }
    placing = false;
    // The map is full: the rest stay at home.
    players.resize(static_cast<size_t>(pid));
    settings.numPlayers = pid;
    if (pid < n) addMessage(-1, MsgKind::Info, "This map has room for " + std::to_string(pid) + " empires, so " + std::to_string(n - pid) + " stayed away.");
    addMessage(-1, MsgKind::Info, "Claim the neutral cities: walk any unit into one. Each city pays tax every turn.");
    if (pid < 2) {
        checkVictory();
        return;
    }
    startTurn();
}

void Game::rebuildDerived() {
    for (Tile& t : map.editTiles()) t.city = t.mine = -1;
    for (const City& c : cities) map.edit(c.pos()).city = static_cast<int32_t>(c.id());
    for (size_t i = 0; i < mines.size(); ++i) map.edit(mines[i].pos).mine = static_cast<int32_t>(i);
}

}  // namespace im
