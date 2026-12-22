#include "save/Save.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace im {

namespace {

constexpr const char* kMagic = "IRONMARCH-SAVE";
constexpr int kVersion = 3;  // 3 added Player::breakthroughs; version 2 saves still load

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
        if (!(is >> len) || !is.get(colon) || colon != ':' || len > (1u << 20)) {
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
    tiles.reserve(g.map.tiles.size() * 2);
    for (const Tile& t : g.map.tiles) {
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

    o.i(static_cast<long long>(g.units.size()));
    o.nl();
    for (const Unit& u : g.units) {
        o.i(u.id());
        o.i(u.type());
        o.i(u.owner());
        o.p(u.pos());
        o.i(u.hp());
        o.i(u.hasMoved());
        o.i(u.isDone());
        o.i(u.kills());
        o.nl();
    }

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
    if (version != kVersion && version != 2) return fail("This save is from an older version of Ironmarch.");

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
    if (!in.ok || w <= 0 || h <= 0 || w > 256 || h > 256) return fail("Corrupt map header.");
    ng.map.resize(w, h);
    const std::string tiles = in.s();
    if (tiles.size() != ng.map.tiles.size() * 2) return fail("Corrupt map data.");
    for (size_t k = 0; k < ng.map.tiles.size(); ++k) {
        const int t = tiles[k * 2] - 'a';
        if (t < 0 || t >= static_cast<int>(Terrain::Count)) return fail("Corrupt tile.");
        ng.map.tiles[k].terrain = static_cast<Terrain>(t);
        ng.map.tiles[k].road = tiles[k * 2 + 1] == 'r';
    }

    const int np = in.n();
    if (!in.ok || np < 1 || np > kMaxPlayers) return fail("Corrupt player list.");
    for (int i = 0; i < np; ++i) {
        Player p;
        p.id = i;
        p.name = in.s();
        p.empire = in.s();
        p.color = std::clamp(in.n(), 0, kMaxPlayers - 1);
        p.human = in.b();
        p.alive = in.b();
        p.money = in.n();
        p.research = in.n();
        p.rp = in.n();
        const std::string un = in.s();
        if (un.size() != static_cast<size_t>(U_Count)) return fail("Corrupt research data.");
        for (int t = 0; t < U_Count; ++t) p.unlocked[static_cast<size_t>(t)] = un[static_cast<size_t>(t)] == '1';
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
    if (!in.ok || nc < 0 || nc > 1000) return fail("Corrupt city list.");
    for (int i = 0; i < nc; ++i) {
        std::string name = in.s();
        const int owner = in.n();
        const P pos = in.p();
        const int size = std::clamp(in.n(), 1, 4);
        City c(i, std::move(name), pos, size);
        c.setOwner(owner);
        if (in.b()) c.markCapital();
        const std::string has = in.s();
        if (has.size() != static_cast<size_t>(B_Count)) return fail("Corrupt building data.");
        for (int b = 0; b < B_Count; ++b)
            if (has[static_cast<size_t>(b)] == '1') c.addBuilding(b);
        (void)in.b();  // the unused "recruited" flag
        if (!ng.map.inBounds(c.pos()) || c.owner() < kNeutral || c.owner() >= np) return fail("Corrupt city.");
        ng.cities.push_back(c);
    }

    const int nu = in.n();
    if (!in.ok || nu < 0 || nu > 100000) return fail("Corrupt unit list.");
    for (int i = 0; i < nu; ++i) {
        const int id = in.n();
        const int type = in.n();
        const int owner = in.n();
        const P pos = in.p();
        const int hp = in.n();
        const bool moved = in.b();
        const bool done = in.b();
        const int kills = in.n();
        if (type < 0 || type >= U_Count || owner < 0 || owner >= np || !ng.map.inBounds(pos) || hp < 1 || hp > kMaxHp)
            return fail("Corrupt unit.");
        std::unique_ptr<Unit> u = UnitCatalog::instance().create(type, id, owner, pos);
        u->restore(hp, moved, done, kills);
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
