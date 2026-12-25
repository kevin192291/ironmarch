#include "save/Save.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace im {

namespace {

constexpr const char* kMagic = "IRONMARCH-SAVE";
// 3 added Player::breakthroughs; 4 added aircraft, the Radar, movement points used and units aboard
// transports; 5 added mines, Trucks and Bulldozers, and doubled the movement points of ground units;
// 6 added factories at mines.
// Version 2 to 5 saves still load.
constexpr int kVersion = 6;
constexpr size_t kUnitTypesV3 = 8;  // how many kinds there were up to version 3
constexpr size_t kUnitTypesV4 = 16;
constexpr size_t kBuildingTypesV3 = 5;
constexpr size_t kUnitTypesV5 = 18;
constexpr size_t kBuildingTypesV4 = 6;

// Is a list with one entry for each kind of unit or building as long as it should be? Kinds are only ever added
// at the end, so a save of the current version made before the newest ones existed has a shorter list.
bool fits(size_t length, size_t kindsThen, int version, int kindsNow) {
    return version < kVersion ? length == kindsThen : length >= kindsThen && length <= static_cast<size_t>(kindsNow);
}

constexpr size_t kMaxText = 2u * kMaxMapSide * kMaxMapSide;  // the longest text there is: a map, two characters a tile

class Out {
public:
    void i(long long v) { os << v << ' '; }
    void u(uint64_t v) { os << v << ' '; }
    void s(const std::string& str) { os << str.size() << ':' << str << ' '; }
    void p(P v) {
        i(v.x);
        i(v.y);
    }
    void nl() { os << '\n'; }
    std::string str() const { return os.str(); }

private:
    std::ostringstream os;
};

class In {
public:
    explicit In(const std::string& d) : is(d) {}
    long long i() {
        long long v = 0;
        if (!(is >> v)) ok = false;
        return v;
    }
    int n() { return static_cast<int>(i()); }
    bool b() { return i() != 0; }
    uint64_t u() {
        uint64_t v = 0;
        if (!(is >> v)) ok = false;
        return v;
    }
    std::string s() {
        size_t len = 0;
        char colon = 0;
        if (!(is >> len) || !is.get(colon) || colon != ':' || len > kMaxText) {
            ok = false;
            return {};
        }
        std::string r(len, '\0');
        if (len > 0 && !is.read(r.data(), static_cast<std::streamsize>(len))) ok = false;
        return r;
    }
    P p() {
        const int x = n();
        const int y = n();
        return {x, y};
    }
    bool ok = true;

private:
    std::istringstream is;
};

void writeUnit(Out& o, const Unit& u) {
    o.i(u.id());
    o.i(u.type());
    o.i(u.owner());
    o.p(u.pos());
    o.i(u.hp());
    o.i(u.hasMoved());
    o.i(u.isDone());
    o.i(u.kills());
    o.i(u.movesUsed());
    o.i(static_cast<long long>(u.cargo().size()));
    o.nl();
    for (const auto& passenger : u.cargo()) writeUnit(o, *passenger);
}

// Reads one unit and everyone aboard it; null if the data makes no sense.
std::unique_ptr<Unit> readUnit(In& in, int version, int players, const Map& map) {
    const int id = in.n();
    const int type = in.n();
    const int owner = in.n();
    const P pos = in.p();
    const int hp = in.n();
    const bool moved = in.b();
    const bool done = in.b();
    const int kills = in.n();
    int used = version >= 4 ? in.n() : -1;
    const int aboard = version >= 4 ? in.n() : 0;
    if (!in.ok || type < 0 || type >= U_Count || owner < 0 || owner >= players || !map.inBounds(pos) || hp < 1 || hp > kMaxHp) return nullptr;
    std::unique_ptr<Unit> u = UnitCatalog::instance().create(type, id, owner, pos);
    if (version == 4 && !u->isAir()) used *= 2;
    u->restore(hp, moved, done, kills, used);
    if (aboard < 0 || aboard > u->capacity()) return nullptr;
    for (int i = 0; i < aboard; ++i) {
        std::unique_ptr<Unit> passenger = readUnit(in, version, players, map);
        if (!passenger || passenger->isAir() || passenger->owner() != owner) return nullptr;
        u->cargo().push_back(std::move(passenger));
    }
    return u;
}

}  // namespace

std::string saveToString(const Game& g) {
    Out o;
    o.s(kMagic);
    o.i(kVersion);
    o.nl();
    const GameSettings& st = g.settings;
    o.i(st.mapW);
    o.i(st.mapH);
    o.i(st.numPlayers);
    o.i(st.numHumans);
    o.i(static_cast<int>(st.difficulty));
    o.i(st.turnLimit);
    o.u(st.seed);
    o.nl();
    o.i(g.turn);
    o.i(g.current);
    o.i(g.nextUnitId);
    o.i(g.over);
    o.i(g.winner);
    o.s(g.overReason);
    o.u(g.rng.state);
    o.nl();

    o.i(g.map.w);
    o.i(g.map.h);
    std::string tiles;
    tiles.reserve(g.map.tiles().size() * 2);
    for (const Tile& t : g.map.tiles()) {
        tiles.push_back(static_cast<char>('a' + static_cast<int>(t.terrain)));
        tiles.push_back(t.road ? 'r' : '-');
    }
    o.s(tiles);
    o.nl();

    o.i(static_cast<long long>(g.players.size()));
    o.nl();
    for (const Player& p : g.players) {
        o.s(p.name);
        o.s(p.empire);
        o.i(p.color);
        o.i(p.human);
        o.i(p.alive);
        o.i(p.money);
        o.i(p.research);
        o.i(p.rp);
        std::string un;
        for (bool b : p.unlocked) un.push_back(b ? '1' : '0');
        o.s(un);
        o.i(p.kills);
        o.i(p.losses);
        o.i(p.claimed);
        o.i(p.eliminatedTurn);
        o.i(p.aiDoneTurn);
        o.i(p.breakthroughs);
        o.nl();
    }

    o.i(static_cast<long long>(g.cities.size()));
    o.nl();
    for (const City& c : g.cities) {
        o.s(c.name());
        o.i(c.owner());
        o.p(c.pos());
        o.i(c.size());
        o.i(c.isCapital());
        std::string has;
        for (int b = 0; b < B_Count; ++b) has.push_back(c.has(b) ? '1' : '0');
        o.s(has);
        o.i(0);  // was "recruited this turn"; no longer used, kept so old saves still load
        o.nl();
    }

    o.i(static_cast<long long>(g.mines.size()));
    o.nl();
    for (const Mine& m : g.mines) {
        o.p(m.pos);
        o.i(static_cast<int>(m.kind));
        o.i(m.open);
        o.i(m.stock);
        o.i(m.factory);
        o.nl();
    }

    o.i(static_cast<long long>(g.units.size()));
    o.nl();
    for (const Unit& u : g.units) writeUnit(o, u);

    o.i(static_cast<long long>(g.log.size()));
    o.nl();
    for (const Message& m : g.log) {
        o.i(m.turn);
        o.i(m.player);
        o.i(static_cast<int>(m.kind));
        o.s(m.text);
        o.p(m.where);
        o.nl();
    }
    return o.str();
}

bool loadFromString(Game& g, const std::string& data, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    In in(data);
    if (in.s() != kMagic) return fail("Not an Ironmarch save file.");
    const int version = in.n();
    if (version < 2 || version > kVersion) return fail("This save is from an older version of Ironmarch.");

    Game ng;
    GameSettings& st = ng.settings;
    st.mapW = in.n();
    st.mapH = in.n();
    st.numPlayers = in.n();
    st.numHumans = in.n();
    st.difficulty = static_cast<Difficulty>(std::clamp(in.n(), 0, 2));
    st.turnLimit = in.n();
    st.seed = in.u();
    ng.turn = in.n();
    ng.current = in.n();
    ng.nextUnitId = in.n();
    ng.over = in.b();
    ng.winner = in.n();
    ng.overReason = in.s();
    ng.rng.state = in.u();

    const int w = in.n();
    const int h = in.n();
    if (!in.ok || w <= 0 || h <= 0 || w > kMaxMapSide || h > kMaxMapSide) return fail("Corrupt map header.");
    ng.map.resize(w, h);
    const std::string tiles = in.s();
    if (tiles.size() != ng.map.tiles().size() * 2) return fail("Corrupt map data.");
    Map::Tiles& grid = ng.map.editTiles();
    for (size_t k = 0; k < grid.size(); ++k) {
        const int t = tiles[k * 2] - 'a';
        if (t < 0 || t >= static_cast<int>(Terrain::Count)) return fail("Corrupt tile.");
        grid[k].terrain = static_cast<Terrain>(t);
        grid[k].road = tiles[k * 2 + 1] == 'r';
    }

    const int np = in.n();
    if (!in.ok || np < 1 || np > w * h) return fail("Corrupt player list.");
    for (int i = 0; i < np; ++i) {
        Player p;
        p.id = i;
        p.name = in.s();
        p.empire = in.s();
        p.color = std::max(0, in.n());
        p.human = in.b();
        p.alive = in.b();
        p.money = in.n();
        p.research = in.n();
        p.rp = in.n();
        const std::string un = in.s();
        if (!fits(un.size(), version <= 3 ? kUnitTypesV3 : version == 4 ? kUnitTypesV4 : kUnitTypesV5, version, U_Count)) return fail("Corrupt research data.");
        for (size_t t = 0; t < un.size(); ++t) p.unlocked[t] = un[t] == '1';
        for (int t = static_cast<int>(un.size()); t < U_Count; ++t) p.unlocked[static_cast<size_t>(t)] = unitKind(t).knownFromStart();
        if (p.research < -1 || p.research >= U_Count) return fail("Corrupt research target.");
        p.kills = in.n();
        p.losses = in.n();
        p.claimed = in.n();
        p.eliminatedTurn = in.n();
        p.aiDoneTurn = in.n();
        if (version >= 3) p.breakthroughs = std::clamp(in.n(), 0, 20);
        ng.players.push_back(p);
    }

    const int nc = in.n();
    if (!in.ok || nc < 0 || nc > w * h) return fail("Corrupt city list.");
    for (int i = 0; i < nc; ++i) {
        std::string name = in.s();
        const int owner = in.n();
        const P pos = in.p();
        const int size = std::clamp(in.n(), 1, 4);
        City c(i, std::move(name), pos, size);
        c.setOwner(owner);
        if (in.b()) c.markCapital();
        const std::string has = in.s();
        if (!fits(has.size(), version <= 3 ? kBuildingTypesV3 : kBuildingTypesV4, version, B_Count)) return fail("Corrupt building data.");
        for (size_t b = 0; b < has.size(); ++b)
            if (has[b] == '1') c.addBuilding(static_cast<int>(b));
        (void)in.b();  // the unused "recruited" flag
        if (!ng.map.inBounds(c.pos()) || c.owner() < kNeutral || c.owner() >= np) return fail("Corrupt city.");
        ng.cities.push_back(c);
    }

    const int mineCount = version >= 5 ? in.n() : 0;
    if (!in.ok || mineCount < 0 || mineCount > w * h) return fail("Corrupt mine list.");
    for (int i = 0; i < mineCount; ++i) {
        Mine m;
        m.pos = in.p();
        const int kind = in.n();
        m.open = in.b();
        m.stock = in.n();
        if (version >= 6) m.factory = in.b();
        if (!in.ok || !ng.map.inBounds(m.pos) || kind < 0 || kind >= static_cast<int>(MineKind::Count) || m.stock < 0) return fail("Corrupt mine.");
        m.kind = static_cast<MineKind>(kind);
        ng.mines.push_back(m);
    }

    const int nu = in.n();
    if (!in.ok || nu < 0 || nu > 10000000) return fail("Corrupt unit list.");
    for (int i = 0; i < nu; ++i) {
        std::unique_ptr<Unit> u = readUnit(in, version, np, ng.map);
        if (!u) return fail("Corrupt unit.");
        ng.units.add(std::move(u));
    }

    const int nm = in.n();
    if (!in.ok || nm < 0 || nm > 100000) return fail("Corrupt message log.");
    for (int i = 0; i < nm; ++i) {
        Message m;
        m.turn = in.n();
        m.player = in.n();
        m.kind = static_cast<MsgKind>(std::clamp(in.n(), 0, static_cast<int>(MsgKind::City)));
        m.text = in.s();
        m.where = in.p();
        ng.log.push_back(m);
    }
    if (!in.ok) return fail("The save file is truncated.");
    if (ng.current < 0 || ng.current >= np) return fail("Corrupt turn data.");
    ng.rebuildDerived();
    g = std::move(ng);
    return true;
}

bool saveToFile(const Game& g, const std::string& path) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        const std::string data = saveToString(g);
        f.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

bool loadFromFile(Game& g, const std::string& path, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (error) *error = "No saved game found.";
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return loadFromString(g, ss.str(), error);
}

}  // namespace im
