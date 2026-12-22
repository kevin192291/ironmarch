// The combat formula and the attack preview.
#include <gtest/gtest.h>

#include "TestHelpers.hpp"
#include "game/Combat.hpp"

using namespace im;

TEST(Combat, EvenFightOnOpenGround) {
    // 12 * 3 / (3 + 3) * 10/10 = 6
    EXPECT_EQ(combat::strike(unitKind(U_Infantry), kMaxHp, unitKind(U_Infantry), 0), 6);
}

TEST(Combat, HealthScalesTheBlow) {
    EXPECT_EQ(combat::strike(unitKind(U_Infantry), 5, unitKind(U_Infantry), 0), 3);
}

TEST(Combat, CoverReducesDamage) {
    const int open = combat::strike(unitKind(U_LightTank), kMaxHp, unitKind(U_Infantry), 0);
    const int city = combat::strike(unitKind(U_LightTank), kMaxHp, unitKind(U_Infantry), City::kDefensePct);
    EXPECT_LT(city, open);
}

TEST(Combat, AlwaysAtLeastOneAtMostFull) {
    EXPECT_EQ(combat::strike(unitKind(U_Infantry), 1, unitKind(U_HeavyTank), 80), 1);
    EXPECT_LE(combat::strike(unitKind(U_HeavyTank), kMaxHp, unitKind(U_Recon), 0), kMaxHp);
}

TEST(Combat, PreviewCountsTheCounterAttack) {
    auto g = test::newGame();
    g->units.clear();
    const auto [a, b] = test::freeNeighbours(*g);
    Unit& tank = test::place(*g, U_LightTank, 0, a);
    Unit& foe = test::place(*g, U_LightTank, 1, b);
    const AttackPreview pv = g->preview(tank, a, foe);
    EXPECT_GT(pv.dmg, 0);
    EXPECT_GT(pv.counter, 0);  // tanks strike back at units beside them
}

TEST(Combat, GunsDoNotStrikeBack) {
    auto g = test::newGame();
    g->units.clear();
    const auto [a, b] = test::freeNeighbours(*g);
    Unit& tank = test::place(*g, U_LightTank, 0, a);
    Unit& gun = test::place(*g, U_Artillery, 1, b);
    EXPECT_EQ(g->preview(tank, a, gun).counter, 0);
}
