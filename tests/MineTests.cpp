// Mines: Bulldozers open them, Trucks bring in the credits.
#include <gtest/gtest.h>

#include "TestHelpers.hpp"
#include "ai/ComputerPlayer.hpp"
#include "save/Save.hpp"

using namespace im;

namespace {

// A flat board with player 0's capital at (5, 5), player 1's at (25, 15) and a gold mine at (10, 5).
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
    g->mines = {{{10, 5}, MineKind::Gold, false, 0}};
    g->rebuildDerived();
    return g;
}

void round(Game& g) {
    g.endTurn();
    g.endTurn();
}

}  // namespace

TEST(Mines, OnlyABulldozerOpensThemOnTheTileOrBesideIt) {
    auto g = field();
    const int truck = test::place(*g, U_Truck, 0, {10, 5}).id();
    const int far = test::place(*g, U_Bulldozer, 0, {12, 5}).id();
    const int near = test::place(*g, U_Bulldozer, 0, {10, 6}).id();
    EXPECT_FALSE(g->openMine(truck));
    EXPECT_FALSE(g->openMine(far));
    ASSERT_TRUE(g->openMine(near));
    EXPECT_TRUE(g->mines[0].open);
    EXPECT_TRUE(g->unit(near)->isDone());
    EXPECT_FALSE(g->openMine(near));
}

TEST(Mines, PayOnlyWithATruckStationedThere) {
    auto g = field();
    const int yield = g->mines[0].yield();
    const int tax = g->income(0);
    const int truck = test::place(*g, U_Truck, 0, {8, 5}).id();
    EXPECT_EQ(g->income(0), tax);

    // Closed: nothing, not even with the Truck there.
    ASSERT_TRUE(g->move(truck, {10, 5}));
    EXPECT_EQ(g->income(0), tax);
    round(*g);
    EXPECT_EQ(g->mines[0].stock, 0);

    // Open, but the Truck is away: the credits pile up there.
    g->mines[0].open = true;
    ASSERT_TRUE(g->move(truck, {9, 5}));
    int money = g->players[0].money;
    round(*g);
    round(*g);
    EXPECT_EQ(g->players[0].money, money + 2 * tax);
    EXPECT_EQ(g->mines[0].stock, 2 * yield);

    // The Truck comes: what waited, and then the yield every turn.
    ASSERT_TRUE(g->move(truck, {10, 5}));
    EXPECT_EQ(g->income(0), tax + yield);
    EXPECT_FALSE(g->wantsOrders(*g->unit(truck)));
    money = g->players[0].money;
    round(*g);
    EXPECT_EQ(g->players[0].money, money + tax + 3 * yield);
    round(*g);
    EXPECT_EQ(g->players[0].money, money + 2 * tax + 4 * yield);
    EXPECT_EQ(g->mines[0].stock, 0);
}

TEST(Mines, StockHasALimitAndGoesToWhoeverComes) {
    auto g = field();
    g->mines[0].open = true;
    for (int i = 0; i < kMineStockTurns + 5; ++i) round(*g);
    EXPECT_EQ(g->mines[0].stock, g->mines[0].yield() * kMineStockTurns);
    const int stock = g->mines[0].stock;
    test::place(*g, U_Truck, 1, {10, 5});
    const int before = g->players[1].money, inc = g->income(1);
    g->endTurn();
    EXPECT_EQ(g->players[1].money, before + inc + stock);
}

TEST(Mines, NoBaseOnTopOfOne) {
    auto g = field();
    std::string why;
    EXPECT_FALSE(g->canFoundBase({10, 5}, &why));
    EXPECT_FALSE(why.empty());
}

TEST(Mines, WorkersAreUnarmedAndCannotHitBack) {
    auto g = field();
    Unit& truck = test::place(*g, U_Truck, 0, {10, 5});
    Unit& foe = test::place(*g, U_Infantry, 1, {11, 5});
    EXPECT_TRUE(g->attackTargets(truck).empty());
    EXPECT_EQ(g->preview(foe, foe.pos(), truck).counter, 0);
}

TEST(Mines, SurviveSaving) {
    auto g = field();
    g->mines[0].open = true;
    round(*g);
    const std::string data = saveToString(*g);
    Game loaded;
    std::string why;
    ASSERT_TRUE(loadFromString(loaded, data, &why)) << why;
    EXPECT_EQ(saveToString(loaded), data);
    ASSERT_NE(loaded.mineAt({10, 5}), nullptr);
    EXPECT_EQ(loaded.mineAt({10, 5})->stock, g->mines[0].stock);
}

TEST(Mines, ComputerPlayersWorkThem) {
    auto g = field();
    g->turn = 5;
    g->cities[0].addBuilding(B_Factory);
    g->players[0].money = 200;
    ComputerPlayer ai;
    for (int i = 0; i < 10; ++i) {
        ai.playTurn(*g, g->current);
        g->endTurn();
    }
    EXPECT_TRUE(g->mines[0].open);
    int working = 0;
    for (const Unit& u : g->units) working += g->workedMine(u) ? 1 : 0;
    EXPECT_EQ(working, 1);
}

TEST(Mines, AFactoryCostsFiftyAndAddsAFifth) {
    auto g = field();
    g->players[0].money = 49;
    std::string why;
    EXPECT_FALSE(g->canBuildMineFactory(0, &why)) << "still closed";
    g->mines[0].open = true;
    EXPECT_FALSE(g->buildMineFactory(0)) << "no Truck";
    test::place(*g, U_Truck, 0, {10, 5});
    EXPECT_FALSE(g->buildMineFactory(0)) << "too dear";
    EXPECT_FALSE(g->mines[0].factory);
    g->players[0].money = 60;
    const int before = g->income(0);
    ASSERT_TRUE(g->buildMineFactory(0));
    EXPECT_EQ(g->players[0].money, 10);
    EXPECT_EQ(g->mines[0].yield(), 24);
    EXPECT_EQ(g->income(0), before + 4);
    g->players[0].money = 100;
    EXPECT_FALSE(g->buildMineFactory(0)) << "only one";
    EXPECT_EQ(g->players[0].money, 100);
    EXPECT_FALSE(g->canBuildMineFactory(-1));
    EXPECT_FALSE(g->canBuildMineFactory(1));
}

TEST(Mines, OnlyWhoeverWorksAMineCanBuildThere) {
    auto g = field();
    g->mines[0].open = true;
    g->players[0].money = g->players[1].money = 100;
    test::place(*g, U_Truck, 1, {10, 5});
    EXPECT_FALSE(g->buildMineFactory(0));
    g->endTurn();
    EXPECT_TRUE(g->buildMineFactory(0));
}

TEST(Mines, FactoryYieldsAreRoundedToTheNearestCredit) {
    EXPECT_EQ((Mine{{0, 0}, MineKind::Gold, true, 0, true}.yield()), 24);
    EXPECT_EQ((Mine{{0, 0}, MineKind::Coal, true, 0, true}.yield()), 17);
    EXPECT_EQ((Mine{{0, 0}, MineKind::Wood, true, 0, true}.yield()), 12);
}

TEST(Mines, FactoriesAreSavedAndOlderSavesHaveNone) {
    auto g = field();
    g->mines[0] = {{10, 5}, MineKind::Gold, true, 40, true};
    std::string data = saveToString(*g);
    Game loaded;
    ASSERT_TRUE(loadFromString(loaded, data));
    EXPECT_TRUE(loaded.mines[0].factory);
    // The same game as version 5 wrote it.
    const auto swap = [&](const std::string& from, const std::string& to) {
        const size_t at = data.find(from);
        ASSERT_NE(at, std::string::npos) << from;
        data.replace(at, from.size(), to);
    };
    swap("SAVE 6 ", "SAVE 5 ");
    swap("10 5 0 1 40 1 \n", "10 5 0 1 40 \n");
    ASSERT_TRUE(loadFromString(loaded, data));
    EXPECT_FALSE(loaded.mines[0].factory);
    EXPECT_EQ(loaded.mines[0].stock, 40);
}

TEST(Mines, ComputerPlayersAddFactories) {
    auto g = field();
    g->mines[0].open = true;
    g->turn = 5;
    g->players[0].money = 300;
    test::place(*g, U_Truck, 0, {10, 5});
    ComputerPlayer ai;
    ai.playTurn(*g, 0);
    EXPECT_TRUE(g->mines[0].factory);
}
