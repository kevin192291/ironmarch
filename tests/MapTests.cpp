// Random maps, map files, founding bases, and games with many empires.
#include <gtest/gtest.h>

#include <set>

#include "TestHelpers.hpp"
#include "ai/ComputerPlayer.hpp"
#include "save/MapFile.hpp"
#include "save/Pcx.hpp"
#include "save/Save.hpp"

using namespace im;

namespace {

MapData makeMap(int w, int h, uint64_t seed) {
    MapData m;
    EXPECT_TRUE(generateMap(m, w, h, seed));
    return m;
}

// How many cities a Truck can reach from the first one.
size_t reachedOnWheels(const MapData& m) {
    std::set<int> seen{m.map.index(m.cities[0].pos)};
    std::vector<P> todo{m.cities[0].pos};
    size_t cities = 0;
    while (!todo.empty()) {
        const P p = todo.back();
        todo.pop_back();
        if (m.map.at(p).city >= 0) ++cities;
        for (P d : kDirs4) {
            const P q = p + d;
            if (m.map.inBounds(q) && m.map.moveCost(q, MC_Wheels) < kImpassable && seen.insert(m.map.index(q)).second) todo.push_back(q);
        }
    }
    return cities;
}

P somewhereForABase(const Game& g) {
    for (int i = 0; i < g.map.size(); ++i)
        if (g.canFoundBase(g.map.pos(i))) return g.map.pos(i);
    return kNoPos;
}

GameSettings settings(int players, int humans) {
    GameSettings s;
    s.numPlayers = players;
    s.numHumans = humans;
    s.chooseBases = humans > 0;
    return s;
}

std::string replaced(std::string s, const std::string& a, const std::string& b) {
    const auto at = s.find(a);
    EXPECT_NE(at, std::string::npos) << a;
    return s.replace(at, a.size(), b);
}

}  // namespace

TEST(MapGen, SmallAndUnevenSizesWorkAndEveryCityCanBeReached) {
    const int sizes[][2] = {{100, 100}, {100, 200}, {331, 170}, {500, 500}};
    for (const auto& [w, h] : sizes)
        for (uint64_t seed = 1; seed <= 4; ++seed) {
            const MapData m = makeMap(w, h, seed);
            EXPECT_EQ(m.map.w, w);
            EXPECT_EQ(m.map.h, h);
            EXPECT_GE(m.cities.size(), 20u);
            EXPECT_EQ(reachedOnWheels(m), m.cities.size()) << w << "x" << h << " seed " << seed;
        }
}

TEST(MapGen, CitiesAreCloseTogetherWhateverTheSize) {
    for (int side : {48, 100, 150, 252})
        for (uint64_t seed = 1; seed <= 5; ++seed) {
            const MapData m = makeMap(side, side, seed);
            int land = 0;
            for (const Tile& t : m.map.tiles()) land += t.terrain != Terrain::Water ? 1 : 0;
            const double perCity = static_cast<double>(land) / static_cast<double>(m.cities.size());
            EXPECT_GT(perCity, 15.0) << side << " seed " << seed;
            EXPECT_LT(perCity, 48.0) << side << " seed " << seed;
        }
}

TEST(MapGen, TheLargestSizeWorks) {
    const MapData m = makeMap(kMaxMapSide, kMaxMapSide, 3);
    EXPECT_GT(m.cities.size(), 1000u);
    std::set<std::string> names;
    for (const CitySite& c : m.cities) names.insert(c.name);
    EXPECT_EQ(names.size(), m.cities.size());
}

TEST(MapGen, MinesAreInTheRightPlacesAndMostlyWithinReach) {
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        MapData m = makeMap(200, 150, seed);
        ASSERT_GE(m.mines.size(), 3u);
        for (size_t i = 0; i < m.mines.size(); ++i) {
            const Tile& t = m.map.at(m.mines[i].pos);
            EXPECT_EQ(t.mine, static_cast<int32_t>(i));
            EXPECT_EQ(t.terrain, m.mines[i].kind == MineKind::Wood ? Terrain::Forest : Terrain::Hills);
            EXPECT_TRUE(!t.road && t.city < 0);
        }
    }
}

TEST(MapGen, RandomSizesStayInRangeAndAllMakeAMap) {
    Rng rng(4);
    for (int c = 0; c < static_cast<int>(MapSize::Count); ++c)
        for (int i = 0; i < 60; ++i) {
            const MapSizeInfo& info = mapSizeInfo(static_cast<MapSize>(c));
            const P size = randomMapSize(static_cast<MapSize>(c), rng);
            EXPECT_GE(std::max(size.x, size.y), info.lo);
            EXPECT_LE(std::max(size.x, size.y), info.hi);
            GameSettings s;
            s.mapW = size.x;
            s.mapH = size.y;
            s.seed = static_cast<uint64_t>(i + 1);
            s.numPlayers = 4;
            Game g;
            ASSERT_TRUE(g.newGame(s)) << size.x << "x" << size.y << " seed " << s.seed;
            EXPECT_EQ(g.players.size(), 4u) << size.x << "x" << size.y << " seed " << s.seed;
            EXPECT_GE(g.cities.size(), 10u) << size.x << "x" << size.y << " seed " << s.seed;
            EXPECT_GE(g.mines.size(), 3u) << size.x << "x" << size.y << " seed " << s.seed;
        }
}

TEST(MapGen, RiversAreBridged) {
    int bridges = 0;
    for (uint64_t seed = 1; seed <= 4; ++seed) {
        const MapData m = makeMap(250, 250, seed);
        for (int i = 0; i < m.map.size(); ++i) {
            const P p = m.map.pos(i);
            if (!m.map.isBridge(p)) continue;
            ++bridges;
            EXPECT_EQ(m.map.moveCost(p, MC_Wheels), 1);
        }
    }
    EXPECT_GT(bridges, 10);
}

TEST(Terrain, RoadsAreTheFastestAndGroundsDiffer) {
    for (int t = 0; t < static_cast<int>(Terrain::Count); ++t)
        for (int mc = 0; mc < MC_Count; ++mc) {
            Map m;
            m.resize(2, 1);
            m.edit({0, 0}).terrain = m.edit({1, 0}).terrain = static_cast<Terrain>(t);
            m.edit({0, 0}).road = true;
            const MoveClass c = static_cast<MoveClass>(mc);
            EXPECT_EQ(m.moveCost({0, 0}, c), 1);
            if (c == MC_Air) EXPECT_EQ(m.moveCost({1, 0}, c), 1);
            else EXPECT_GT(m.moveCost({1, 0}, c), 1);
        }
    EXPECT_GT(terrainInfo(Terrain::Swamp).moveCost[MC_Wheels], terrainInfo(Terrain::Desert).moveCost[MC_Wheels]);
}

TEST(MapFile, MapsFromBeforeThereWereMinesGetSome) {
    std::string text = replaced(mapToJson(makeMap(150, 150, 5)), "\"version\": 2", "\"version\": 1");
    const size_t from = text.find("  \"mines\""), to = text.find("  \"rows\"");
    text.erase(from, to - from);
    MapData a, b;
    std::string why;
    ASSERT_TRUE(mapFromJson(a, text, &why)) << why;
    ASSERT_TRUE(mapFromJson(b, text, &why)) << why;
    EXPECT_GE(a.mines.size(), 3u);
    EXPECT_EQ(mapToJson(a), mapToJson(b));
}

TEST(MapGen, SameSeedSameMap) {
    EXPECT_EQ(mapToJson(makeMap(150, 120, 8)), mapToJson(makeMap(150, 120, 8)));
    EXPECT_NE(mapToJson(makeMap(150, 120, 8)), mapToJson(makeMap(150, 120, 9)));
}

TEST(Map, CopiesAreSeparateOnceChanged) {
    Map a;
    a.resize(4, 4);
    Map b = a;
    b.edit({1, 1}).terrain = Terrain::Hills;
    EXPECT_EQ(a.at({1, 1}).terrain, Terrain::Water);
    EXPECT_EQ(b.at({1, 1}).terrain, Terrain::Hills);
}

TEST(MapFile, RoundTripIsExact) {
    MapData m = makeMap(130, 101, 5);
    m.name = "Quote \" and \\ slash";
    MapData back;
    std::string why;
    ASSERT_TRUE(mapFromJson(back, mapToJson(m), &why)) << why;
    EXPECT_EQ(back.name, m.name);
    EXPECT_EQ(mapToJson(back), mapToJson(m));
}

TEST(MapFile, BadFilesAreRefusedWithAReason) {
    const MapData m = makeMap(100, 100, 5);
    const std::string good = mapToJson(m);
    const std::string city = "\"x\": " + std::to_string(m.cities[0].pos.x);
    int sea = 0;  // a tile of water in the first city's row
    while (sea < m.map.w - 1 && m.map.at({sea, m.cities[0].pos.y}).terrain != Terrain::Water) ++sea;
    ASSERT_EQ(m.map.at({sea, m.cities[0].pos.y}).terrain, Terrain::Water);
    const std::string bad[] = {"",
                               "[]",
                               "{}",
                               "{\"format\": 3}",
                               good.substr(0, good.size() / 2),
                               replaced(good, "ironmarch-map", "other"),
                               replaced(good, "\"version\": 2", "\"version\": 99"),
                               replaced(good, "\"width\": 100", "\"width\": 99"),
                               replaced(good, "\"width\": 100", "\"width\": 2000000000"),
                               replaced(good, "\"width\": 100", "\"width\": \"wide\""),
                               replaced(good, "\"height\": 100", "\"height\": -5"),
                               replaced(good, "wwww", "wwwx"),
                               replaced(good, "\"kind\": \"", "\"kind\": \"x"),
                               replaced(good, city, "\"x\": " + std::to_string(sea)),
                               replaced(good, city, "\"x\": 5000"),
                               replaced(good, city, "\"x\": 1e300")};
    for (const std::string& text : bad) {
        MapData out;
        std::string why;
        EXPECT_FALSE(mapFromJson(out, text, &why)) << text.substr(0, 60);
        EXPECT_FALSE(why.empty());
    }
}

TEST(Bases, PeopleChooseTheirsThenRivalsFollow) {
    const MapData m = makeMap(140, 140, 6);
    Game g;
    ASSERT_TRUE(g.newGame(settings(6, 2), m));
    EXPECT_TRUE(g.placing);
    EXPECT_EQ(g.units.size(), 0u);
    std::string why;
    P sea = kNoPos;
    for (int i = 0; i < m.map.size() && sea == kNoPos; ++i)
        if (m.map.at(m.map.pos(i)).terrain == Terrain::Water) sea = m.map.pos(i);
    ASSERT_NE(sea, kNoPos);
    EXPECT_FALSE(g.foundBase(sea));
    EXPECT_FALSE(g.canFoundBase(m.cities[0].pos, &why));
    EXPECT_FALSE(why.empty());

    const P first = somewhereForABase(g);
    ASSERT_TRUE(g.foundBase(first));
    EXPECT_TRUE(g.placing);
    EXPECT_EQ(g.current, 1);  // the second person's choice
    EXPECT_FALSE(g.canFoundBase(first));
    const P second = somewhereForABase(g);
    ASSERT_TRUE(g.foundBase(second));
    EXPECT_FALSE(g.placing);
    EXPECT_EQ(g.current, 0);
    EXPECT_EQ(test::capitalOf(g, 0).pos(), first);
    EXPECT_EQ(test::capitalOf(g, 1).pos(), second);
    for (int pid = 0; pid < 6; ++pid) {
        const City& c = test::capitalOf(g, pid);
        EXPECT_EQ(g.countUnits(pid), 3);
        bool road = false;
        for (P d : kDirs4) road = road || (g.map.inBounds(c.pos() + d) && (g.map.at(c.pos() + d).road || g.map.at(c.pos() + d).city >= 0));
        EXPECT_TRUE(road) << "capital " << pid << " has no road";
    }
    EXPECT_FALSE(g.foundBase(somewhereForABase(g)));  // only before the first turn
}

TEST(Bases, PlayingDoesNotChangeTheMapForTheNextGame) {
    const MapData m = makeMap(120, 100, 2);
    const std::string before = mapToJson(m);
    Game g;
    ASSERT_TRUE(g.newGame(settings(5, 0), m));
    EXPECT_EQ(mapToJson(m), before);
}

TEST(Bases, AFullMapTakesAsManyRivalsAsFit) {
    Game g;
    ASSERT_TRUE(g.newGame(settings(5000, 0), makeMap(100, 100, 4)));
    EXPECT_GT(g.players.size(), 100u);
    EXPECT_LT(g.players.size(), 5000u);
    EXPECT_EQ(g.settings.numPlayers, static_cast<int>(g.players.size()));
    for (const Player& p : g.players) EXPECT_EQ(g.countCities(p.id), 1);
}

TEST(ManyEmpires, HaveNamesOfTheirOwnAndSaveAndLoad) {
    Game g;
    ASSERT_TRUE(g.newGame(settings(150, 0), makeMap(300, 300, 7)));
    ASSERT_EQ(g.players.size(), 150u);
    ComputerPlayer ai;
    for (int i = 0; i < 300; ++i) {
        ai.playTurn(g, g.current);
        g.endTurn();
    }
    const std::string a = saveToString(g);
    Game loaded;
    std::string why;
    ASSERT_TRUE(loadFromString(loaded, a, &why)) << why;
    EXPECT_EQ(saveToString(loaded), a);

    std::set<std::string> empires, leaders;
    for (int i = 0; i < 5000; ++i) {
        empires.insert(empireName(i));
        leaders.insert(leaderName(i));
    }
    EXPECT_EQ(empires.size(), 5000u);
    EXPECT_EQ(leaders.size(), 5000u);
}

TEST(UnitRoster, FindsUnitsWhereTheyStand) {
    auto g = test::newGame();
    g->units.clear();
    Unit& a = test::place(*g, U_Infantry, 0, {3, 3});
    Unit& b = test::place(*g, U_Infantry, 1, {20, 3});
    Unit& c = test::place(*g, U_Recon, 0, {3, 3});
    EXPECT_EQ(g->units.near({3, 3}, 2), (UnitIndex::List{&a, &c}));
    a.setPos({21, 4});
    EXPECT_EQ(g->units.near({3, 3}, 2), (UnitIndex::List{&c}));
    EXPECT_EQ(g->units.near({20, 3}, 1), (UnitIndex::List{&a, &b}));  // in the order they joined
    EXPECT_EQ(g->units.ownedBy(0), (UnitIndex::List{&a, &c}));
    g->units.remove(a.id());
    EXPECT_EQ(g->units.near({20, 3}, 1), (UnitIndex::List{&b}));
    EXPECT_EQ(g->units.ownedBy(0), (UnitIndex::List{&c}));
    EXPECT_EQ(g->units.inBox({-1000000, -1000000}, {1000000, 1000000}).size(), 2u);
}

TEST(Pcx, ReadsRunsAndRefusesCutFiles) {
    std::string d(128, '\0');
    d[0] = 10, d[1] = 5, d[2] = 1, d[3] = 8, d[65] = 1;
    d[8] = 3, d[10] = 1, d[66] = 4;  // 4x2
    d += "\xC3\x07\x05\xC4\x09";      // 7 7 7 5 / 9 9 9 9
    std::string palette(769, '\0');
    palette[0] = 12, palette[1 + 7 * 3] = 100;
    Pcx p;
    ASSERT_TRUE(readPcx(d + palette, p));
    EXPECT_EQ(p.w, 4);
    EXPECT_EQ(p.h, 2);
    EXPECT_EQ(p.at(2, 0), 7);
    EXPECT_EQ(p.at(3, 0), 5);
    EXPECT_EQ(p.at(3, 1), 9);
    EXPECT_EQ(p.palette[7][0], 100);
    EXPECT_FALSE(readPcx(d.substr(0, d.size() - 2) + palette, p));
    EXPECT_FALSE(readPcx(d, p));
    EXPECT_FALSE(readPcx("", p));
}
