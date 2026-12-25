// Aircraft, anti-air, stealth and Radar, transports, and moving on after entering a city.
#include <gtest/gtest.h>

#include <algorithm>

#include "TestHelpers.hpp"
#include "ai/ComputerPlayer.hpp"
#include "save/Save.hpp"

using namespace im;

namespace {

const int kAircraft[] = {U_Drone, U_Helicopter, U_LightJet, U_StrikeJet, U_Warthog, U_StealthBomber, U_Galaxy};

// An empty, flat board with player 0's capital at (5, 5) and player 1's at (25, 15); no other cities.
std::unique_ptr<Game> field() {
    auto g = test::newGame();
    g->units.clear();
    for (Tile& t : g->map.editTiles()) t = Tile{Terrain::Plains, false, -1};
    g->cities.clear();
    for (int pid = 0; pid < 2; ++pid) {
        City c(pid, pid == 0 ? "Home" : "Away", pid == 0 ? P{5, 5} : P{25, 15}, 4);
        c.foundCapital(pid);
        g->cities.push_back(c);
    }
    g->rebuildDerived();
    return g;
}

City& addCity(Game& g, P pos, int owner) {
    City c(static_cast<int>(g.cities.size()), "Town" + std::to_string(g.cities.size()), pos, 2);
    c.setOwner(owner);
    g.cities.push_back(c);
    g.rebuildDerived();
    return g.cities.back();
}

bool contains(const std::vector<P>& v, P p) { return std::find(v.begin(), v.end(), p) != v.end(); }

}  // namespace

TEST(Aircraft, OnlyTheAATankCanTargetThem) {
    for (int air : kAircraft)
        for (int t = 0; t < U_Count; ++t) EXPECT_EQ(unitKind(t).canTarget(unitKind(air)), t == U_AATank) << unitKind(t).name() << " vs " << unitKind(air).name();
    EXPECT_FALSE(unitKind(U_AATank).canTarget(unitKind(U_Infantry)));
}

TEST(Aircraft, GroundUnitsCannotAttackThem) {
    auto g = field();
    Unit& jet = test::place(*g, U_LightJet, 1, {11, 10});
    for (int t : {U_Infantry, U_Bazooka, U_HeavyTank, U_Artillery}) {
        Unit& u = test::place(*g, t, 0, t == U_Artillery ? P{8, 10} : P{10, 10});
        EXPECT_TRUE(g->attackTargets(u).empty()) << u.name();
        EXPECT_FALSE(g->attack(u.id(), jet.pos())) << u.name();
        g->units.remove(u.id());
    }
    EXPECT_EQ(jet.hp(), kMaxHp);
}

TEST(Aircraft, AATankMovesAndShootsThemDown) {
    auto g = field();
    Unit& aa = test::place(*g, U_AATank, 0, {10, 10});
    Unit& jet = test::place(*g, U_LightJet, 1, {17, 10});  // 7 away: move 5, range 3
    ASSERT_TRUE(contains(g->attackTargets(aa), jet.pos()));
    ASSERT_TRUE(g->attack(aa.id(), jet.pos()));
    EXPECT_LT(jet.hp(), kMaxHp);
    EXPECT_NE(aa.pos(), (P{10, 10}));
    EXPECT_TRUE(aa.isDone());
}

TEST(Aircraft, StruckGroundUnitsCannotHitBackButAACan) {
    auto g = field();
    Unit& jet = test::place(*g, U_LightJet, 0, {10, 10});
    Unit& tank = test::place(*g, U_HeavyTank, 1, {11, 10});
    Unit& aa = test::place(*g, U_AATank, 1, {10, 11});
    EXPECT_GT(g->preview(jet, jet.pos(), tank).dmg, 0);
    EXPECT_EQ(g->preview(jet, jet.pos(), tank).counter, 0);
    EXPECT_GT(g->preview(jet, jet.pos(), aa).counter, 0);
}

TEST(Aircraft, FlyOverWaterAndEnemies) {
    auto g = field();
    for (int y = 0; y < g->map.h; ++y) g->map.edit({12, y}).terrain = Terrain::Water;
    test::place(*g, U_Infantry, 1, {11, 10});
    Unit& heli = test::place(*g, U_Helicopter, 0, {10, 10});
    const MoveMap mm = g->moveMap(heli);
    EXPECT_TRUE(mm.canStop({12, 10}));
    EXPECT_EQ(mm.costTo({14, 10}), 4);
    EXPECT_FALSE(mm.canStop({11, 10}));
}

TEST(Aircraft, CannotClaimOrHoldCities) {
    auto g = field();
    City& town = addCity(*g, {10, 10}, kNeutral);
    Unit& drone = test::place(*g, U_Drone, 0, {9, 10});
    EXPECT_FALSE(g->move(drone.id(), town.pos()));
    // A city with only aircraft in it is free for the taking, and the aircraft survives.
    town.setOwner(1);
    Unit& parked = test::place(*g, U_Warthog, 1, town.pos());
    Unit& inf = test::place(*g, U_Infantry, 0, {10, 9});
    ASSERT_TRUE(g->move(inf.id(), town.pos()));
    EXPECT_EQ(town.owner(), 0);
    EXPECT_EQ(parked.hp(), kMaxHp);
    std::string why;
    g->players[0].money = 100;
    EXPECT_TRUE(g->canRecruit(town, U_Infantry, &why)) << why;
    // An AA Tank in the city can shoot at the aircraft right above it.
    Unit& aa = test::place(*g, U_AATank, 0, town.pos());
    EXPECT_TRUE(g->attack(aa.id(), town.pos()));
    EXPECT_LT(parked.hp(), kMaxHp);
}

TEST(Aircraft, DoNotBlockGroundUnits) {
    auto g = field();
    test::place(*g, U_Drone, 1, {11, 10});
    Unit& inf = test::place(*g, U_Infantry, 0, {10, 10});
    EXPECT_TRUE(g->moveMap(inf).canStop({11, 10}));
}

TEST(Stealth, HiddenUntilARadarIsNear) {
    auto g = field();
    Unit& bomber = test::place(*g, U_StealthBomber, 1, {10, 5});
    Unit& aa = test::place(*g, U_AATank, 0, {8, 5});
    EXPECT_TRUE(g->canSee(1, bomber));
    EXPECT_FALSE(g->canSee(0, bomber));
    EXPECT_TRUE(g->attackTargets(aa).empty());
    EXPECT_FALSE(g->attack(aa.id(), bomber.pos()));
    EXPECT_EQ(g->unitAt({10, 5}, 0), nullptr);
    EXPECT_TRUE(g->unitsAt({10, 5}, 0).empty());

    g->cities[0].addBuilding(B_Radar);  // at (5, 5): 5 tiles away
    EXPECT_TRUE(g->canSee(0, bomber));
    EXPECT_TRUE(g->attack(aa.id(), bomber.pos()));
    EXPECT_LT(bomber.hp(), kMaxHp);
    bomber.setPos({15, 5});  // 10 tiles away: out of range
    EXPECT_FALSE(g->canSee(0, bomber));
}

TEST(Stealth, RadarOfAnotherEmpireDoesNotHelp) {
    auto g = field();
    Unit& bomber = test::place(*g, U_StealthBomber, 0, {10, 5});
    g->cities[0].addBuilding(B_Radar);
    EXPECT_FALSE(g->canSee(1, bomber));
}

TEST(Stealth, UnseenBombersDoNotDrawReturnFire) {
    auto g = field();
    Unit& bomber = test::place(*g, U_StealthBomber, 0, {24, 13});
    Unit& aa = test::place(*g, U_AATank, 1, {24, 14});
    EXPECT_EQ(g->preview(bomber, bomber.pos(), aa).counter, 0);
    g->cities[1].addBuilding(B_Radar);
    bomber.takeDamage(6);
    EXPECT_GT(g->preview(bomber, bomber.pos(), aa).counter, 0);
}

TEST(Transport, CarriesFiveUnitsOverWater) {
    auto g = field();
    for (int y = 0; y < g->map.h; ++y) g->map.edit({8, y}).terrain = Terrain::Water;
    const P home = g->cities[0].pos();
    const int plane = test::place(*g, U_Galaxy, 0, home).id();
    for (int i = 0; i < 6; ++i) test::place(*g, U_LightTank, 0, home);
    const std::vector<int> crew = g->boardable(*g->unit(plane));
    ASSERT_EQ(crew.size(), 5u);
    for (int id : crew) EXPECT_TRUE(g->board(id, plane));
    EXPECT_EQ(g->unit(plane)->cargo().size(), 5u);
    EXPECT_EQ(g->countUnits(0), 2);  // the plane and the tank left behind
    EXPECT_TRUE(g->boardable(*g->unit(plane)).empty());

    ASSERT_TRUE(g->move(plane, {12, 5}));
    EXPECT_FALSE(g->unit(plane)->isDone());  // it can still unload
    const P exits[] = {{12, 4}, {13, 5}, {12, 6}, {12, 7}, {14, 5}};
    for (size_t i = 0; i < 5; ++i) EXPECT_TRUE(g->unload(plane, crew[i], exits[i]));
    EXPECT_TRUE(g->unit(plane)->cargo().empty());
    for (size_t i = 0; i < 5; ++i) {
        const Unit* u = g->unit(crew[i]);
        ASSERT_NE(u, nullptr);
        EXPECT_EQ(u->pos(), exits[i]);
        EXPECT_TRUE(u->hasMoved());
        EXPECT_EQ(u->movesLeft(), u->moves() - 2 * manhattan(exits[i], {12, 5}));  // plains cost 2 a tile
        EXPECT_FALSE(u->isDone());
    }
}

TEST(Transport, LoadsAndUnloadsOnTheWayAndFliesOn) {
    auto g = field();
    const int plane = test::place(*g, U_Galaxy, 0, {10, 5}).id();
    const int tank = test::place(*g, U_LightTank, 0, {12, 6}).id();
    const int inf = test::place(*g, U_Infantry, 0, {13, 5}).id();
    ASSERT_TRUE(g->move(plane, {12, 5}));  // it moves, picks two units up...
    EXPECT_EQ(g->unit(plane)->movesLeft(), 8);
    ASSERT_TRUE(g->board(tank, plane));
    ASSERT_TRUE(g->board(inf, plane));
    ASSERT_TRUE(g->move(plane, {15, 5}));  // ...goes on, sets one down...
    ASSERT_TRUE(g->unload(plane, tank, {15, 6}));
    ASSERT_NE(g->unit(tank), nullptr);
    EXPECT_FALSE(g->unit(tank)->isDone());
    EXPECT_EQ(g->unit(tank)->movesLeft(), g->unit(tank)->moves() - 2);
    ASSERT_TRUE(g->board(tank, plane));  // ...takes it back...
    ASSERT_TRUE(g->move(plane, {20, 5}));  // ...and flies until its points are used up
    EXPECT_EQ(g->unit(plane)->movesLeft(), 0);
    EXPECT_FALSE(g->move(plane, {21, 5}));
    EXPECT_TRUE(g->unload(plane, tank, {20, 6}));
    EXPECT_TRUE(g->unload(plane, inf, {20, 8}));
    EXPECT_EQ(g->unit(inf)->movesLeft(), 0);
}

TEST(Transport, WhereverItSetsAUnitDownItCanPickItUpAgain) {
    auto g = field();
    const int plane = test::place(*g, U_Galaxy, 0, {12, 10}).id();
    for (P d : kDirs8) {
        const int id = test::place(*g, U_Infantry, 0, P{12, 10} + d).id();
        ASSERT_EQ(g->boardable(*g->unit(plane)), std::vector<int>{id});
        ASSERT_TRUE(g->board(id, plane));
        g->unit(plane)->cargo().clear();
    }
    // A Truck at work stays at its mine unless it is sent aboard itself.
    g->mines = {{{13, 10}, MineKind::Coal, true, 0}};
    g->rebuildDerived();
    const int truck = test::place(*g, U_Truck, 0, {13, 10}).id();
    EXPECT_TRUE(g->boardable(*g->unit(plane)).empty());
    EXPECT_TRUE(g->board(truck, plane));
}

TEST(Transport, OnlyMovementPointsDecideWhetherAUnitCanGetOff) {
    auto g = field();
    const int plane = test::place(*g, U_Galaxy, 0, {12, 10}).id();
    const int waited = test::place(*g, U_Infantry, 0, {12, 11}).id();
    const int fought = test::place(*g, U_Infantry, 0, {13, 10}).id();
    const Unit& foe = test::place(*g, U_HeavyTank, 1, {14, 10});
    ASSERT_TRUE(g->wait(waited));
    ASSERT_TRUE(g->attack(fought, foe.pos()));
    if (!g->unit(fought)) GTEST_SKIP();
    ASSERT_TRUE(g->board(waited, plane));
    ASSERT_TRUE(g->board(fought, plane));
    ASSERT_TRUE(g->move(plane, {12, 8}));
    EXPECT_FALSE(g->unload(plane, fought, {12, 7}));  // attacking ended its turn
    ASSERT_TRUE(g->unload(plane, waited, {12, 7}));
    EXPECT_FALSE(g->unit(waited)->isDone());
    ASSERT_TRUE(g->move(waited, {12, 6}));
    g->endTurn();
    g->endTurn();
    EXPECT_TRUE(g->unload(plane, fought, {12, 9}));  // a new turn: it has its points back
}

TEST(Transport, SteppingAboardIsFreeAndGettingOffCostsTheWalk) {
    auto g = field();
    g->map.edit({12, 10}).terrain = Terrain::Hills;  // costs 4 on foot
    const int plane = test::place(*g, U_Galaxy, 0, {12, 10}).id();
    const int inf = test::place(*g, U_Infantry, 0, {11, 10}).id();
    ASSERT_TRUE(g->move(inf, {12, 10}));
    ASSERT_EQ(g->unit(plane)->cargo().size(), 1u);
    EXPECT_EQ(g->unit(plane)->cargo()[0]->movesLeft(), 6);
    EXPECT_FALSE(g->unload(plane, inf, {12, 14}));  // too far: 8
    EXPECT_FALSE(g->unload(plane, inf, {12, 10}));  // not under the plane, out in the field
    ASSERT_TRUE(g->unload(plane, inf, {12, 11}));
    EXPECT_EQ(g->unit(inf)->movesLeft(), 4);
    ASSERT_TRUE(g->move(inf, {12, 13}));
}

TEST(Transport, UnloadedInACityUnitsCanGoOn) {
    auto g = field();
    City& town = addCity(*g, {12, 5}, 0);
    const int plane = test::place(*g, U_Galaxy, 0, g->cities[0].pos()).id();
    const int tank = test::place(*g, U_LightTank, 0, g->cities[0].pos()).id();
    ASSERT_TRUE(g->board(tank, plane));
    ASSERT_TRUE(g->move(plane, town.pos()));
    ASSERT_TRUE(g->unload(plane, tank, town.pos()));
    EXPECT_EQ(g->unit(tank)->pos(), town.pos());
    EXPECT_FALSE(g->unit(tank)->hasMoved());
}

TEST(Transport, MovingOntoItBoards) {
    auto g = field();
    const int plane = test::place(*g, U_Galaxy, 0, {12, 10}).id();
    const int inf = test::place(*g, U_Infantry, 0, {10, 10}).id();
    ASSERT_TRUE(g->move(inf, {12, 10}));
    EXPECT_EQ(g->unit(inf), nullptr);
    ASSERT_EQ(g->unit(plane)->cargo().size(), 1u);
    EXPECT_EQ(g->unit(plane)->cargo()[0]->id(), inf);
}

TEST(Transport, NoAircraftAboardAndNothingUnloadsIntoTheSea) {
    auto g = field();
    const int plane = test::place(*g, U_Galaxy, 0, {12, 10}).id();
    const int drone = test::place(*g, U_Drone, 0, {11, 10}).id();
    const int inf = test::place(*g, U_Infantry, 0, {12, 11}).id();
    EXPECT_FALSE(g->board(drone, plane));
    ASSERT_TRUE(g->board(inf, plane));
    for (Tile& t : g->map.editTiles())
        if (t.city < 0) t.terrain = Terrain::Water;
    EXPECT_FALSE(g->canUnload(*g->unit(plane)));
    EXPECT_FALSE(g->unload(plane, inf, {12, 11}));
    EXPECT_EQ(g->unit(plane)->cargo().size(), 1u);
}

TEST(Transport, ShotDownWithEveryoneAboard) {
    auto g = field();
    Unit& plane = test::place(*g, U_Galaxy, 1, {12, 10});
    plane.takeDamage(9);
    plane.cargo().push_back(UnitCatalog::instance().create(U_Infantry, g->nextUnitId++, 1, plane.pos()));
    Unit& aa = test::place(*g, U_AATank, 0, {10, 10});
    ASSERT_TRUE(g->attack(aa.id(), {12, 10}));
    EXPECT_EQ(g->countUnits(1), 0);
    EXPECT_EQ(g->players[1].losses, 2);
}

TEST(Cities, EnteringOneDoesNotEndTheMove) {
    auto g = field();
    City& mine = addCity(*g, {10, 10}, 0);
    City& neutral = addCity(*g, {12, 10}, kNeutral);
    Unit& tank = test::place(*g, U_LightTank, 0, {9, 10});
    const int moves = tank.moves();
    ASSERT_TRUE(g->move(tank.id(), mine.pos()));
    EXPECT_FALSE(tank.isDone());
    EXPECT_EQ(tank.movesLeft(), moves - 1);
    ASSERT_TRUE(g->move(tank.id(), neutral.pos()));  // claiming a city does not end it either
    EXPECT_EQ(neutral.owner(), 0);
    EXPECT_FALSE(tank.isDone());
    EXPECT_EQ(tank.movesLeft(), moves - 4);  // a tile of plains costs 2, a city 1
    while (tank.movesLeft() >= 2) ASSERT_TRUE(g->move(tank.id(), tank.pos() + P{1, 0}));  // nor does open ground
    EXPECT_TRUE(tank.isDone());  // the points are used up
}

TEST(Cities, NoFreeMovementFromHoppingBetweenThem) {
    auto g = field();
    City& town = addCity(*g, {13, 10}, 0);
    Unit& inf = test::place(*g, U_Infantry, 0, {10, 10});
    ASSERT_EQ(inf.moves(), 6);
    ASSERT_TRUE(g->move(inf.id(), town.pos()));
    EXPECT_EQ(inf.movesLeft(), 1);  // not enough for any tile around
    EXPECT_TRUE(inf.isDone());
}

TEST(Cities, GunsStillCannotFireAfterMovingIn) {
    auto g = field();
    City& town = addCity(*g, {10, 10}, 0);
    Unit& gun = test::place(*g, U_Artillery, 0, {9, 10});
    test::place(*g, U_Infantry, 1, {14, 10});
    ASSERT_FALSE(g->attackTargets(gun).empty());
    ASSERT_TRUE(g->move(gun.id(), town.pos()));
    EXPECT_TRUE(g->attackTargets(gun).empty());
    EXPECT_FALSE(gun.isDone());  // but it can drive on
}

TEST(AirSave, CargoAndMovementSurviveSaving) {
    auto g = field();
    City& town = addCity(*g, {10, 10}, 0);
    town.addBuilding(B_Radar);
    Unit& tank = test::place(*g, U_LightTank, 0, {9, 10});
    ASSERT_TRUE(g->move(tank.id(), town.pos()));
    const int plane = test::place(*g, U_Galaxy, 0, {15, 10}).id();
    const int inf = test::place(*g, U_Infantry, 0, {15, 11}).id();
    ASSERT_TRUE(g->board(inf, plane));
    const std::string data = saveToString(*g);
    Game loaded;
    std::string why;
    ASSERT_TRUE(loadFromString(loaded, data, &why)) << why;
    EXPECT_EQ(saveToString(loaded), data);
    EXPECT_EQ(loaded.unit(tank.id())->movesLeft(), tank.movesLeft());
    ASSERT_EQ(loaded.unit(plane)->cargo().size(), 1u);
    EXPECT_EQ(loaded.unit(plane)->cargo()[0]->id(), inf);
    EXPECT_TRUE(loaded.cities[2].has(B_Radar));
    const Game copy = loaded;  // a copied board copies the units aboard
    EXPECT_NE(copy.unit(plane)->cargo()[0].get(), loaded.unit(plane)->cargo()[0].get());
}

TEST(AirAI, BuysAATanksAgainstAircraft) {
    auto g = field();
    g->players[0].unlocked[U_AATank] = true;
    g->players[0].money = 200;
    for (int i = 0; i < 4; ++i) test::place(*g, U_Helicopter, 1, {20 + i, 15});
    ComputerPlayer ai;
    ai.playTurn(*g, 0);
    int aa = 0;
    for (const Unit& u : g->units) aa += u.type() == U_AATank ? 1 : 0;
    EXPECT_GE(aa, 1);
}
