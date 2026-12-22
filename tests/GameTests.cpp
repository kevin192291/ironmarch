// Game rules that need a whole game: recruiting, building, claiming, turns.
#include <gtest/gtest.h>

#include "TestHelpers.hpp"
#include "ai/ComputerPlayer.hpp"
#include "save/Save.hpp"

using namespace im;

TEST(Game, NewGameGivesEachEmpireACapitalAndUnits) {
    auto g = test::newGame();
    for (int pid = 0; pid < 2; ++pid) {
        EXPECT_NO_THROW(test::capitalOf(*g, pid));
        EXPECT_GT(g->countUnits(pid), 0);
        EXPECT_EQ(g->countCities(pid), 1);
    }
    for (const Unit& u : g->units) EXPECT_EQ(u.hp(), kMaxHp);
}

TEST(Game, RecruitedUnitsAreReadyAtOnce) {
    auto g = test::newGame();
    City& cap = test::capitalOf(*g, 0);
    g->players[0].money = 100;
    ASSERT_TRUE(g->recruit(cap.id(), U_Infantry));
    const Unit& u = g->units.back();
    EXPECT_EQ(u.type(), U_Infantry);
    EXPECT_EQ(u.pos(), cap.pos());
    EXPECT_TRUE(g->canAct(u));
    EXPECT_EQ(g->players[0].money, 100 - unitKind(U_Infantry).cost());
}

TEST(Game, VehiclesNeedAFactory) {
    auto g = test::newGame();
    g->players[0].money = 500;
    City* other = nullptr;
    for (City& c : g->cities)
        if (c.isNeutral()) other = &c;
    ASSERT_NE(other, nullptr);
    other->setOwner(0);
    std::string why;
    EXPECT_FALSE(g->canRecruit(*other, U_Recon, &why));
    EXPECT_EQ(why, "Needs a Factory in this city.");
    EXPECT_TRUE(g->canRecruit(*other, U_Infantry));
}

TEST(Game, UnitsMustBeResearchedFirst) {
    auto g = test::newGame();
    g->players[0].money = 500;
    std::string why;
    EXPECT_FALSE(g->canRecruit(test::capitalOf(*g, 0), U_HeavyTank, &why));
    EXPECT_EQ(why, "Research it at a University first.");
}

TEST(Game, BankPaysAtOnce) {
    auto g = test::newGame();
    City& cap = test::capitalOf(*g, 0);
    g->players[0].money = 200;
    const int bonus = (cap.baseTax() + 1) / 2;
    ASSERT_TRUE(g->build(cap.id(), B_Bank));
    EXPECT_TRUE(cap.has(B_Bank));
    EXPECT_EQ(g->players[0].money, 200 - buildingKind(B_Bank).cost() + bonus);
    EXPECT_FALSE(g->canBuild(cap, B_Bank));  // once per city
}

TEST(Game, HospitalTreatsTheUnitsInside) {
    auto g = test::newGame();
    City& cap = test::capitalOf(*g, 0);
    g->players[0].money = 200;
    Unit& hurt = test::place(*g, U_Infantry, 0, cap.pos());
    hurt.takeDamage(6);
    ASSERT_TRUE(g->build(cap.id(), B_Hospital));
    EXPECT_EQ(hurt.hp(), 4 + 5);
}

TEST(Game, WalkingIntoANeutralCityClaimsIt) {
    auto g = test::newGame();
    City* target = nullptr;
    P from = kNoPos;
    for (City& c : g->cities)
        if (c.isNeutral() && (from = test::freeLandBeside(*g, c.pos())) != kNoPos) {
            target = &c;
            break;
        }
    ASSERT_NE(target, nullptr);
    const Unit& u = test::place(*g, U_Infantry, 0, from);
    ASSERT_TRUE(g->move(u.id(), target->pos()));
    EXPECT_EQ(target->owner(), 0);
    EXPECT_EQ(g->players[0].claimed, 1);
}

TEST(Game, SameSeedSameGame) {
    // Everything is deterministic: two games from one seed, played by the AI, end the same.
    auto play = [] {
        auto g = test::newGame(5);
        ComputerPlayer ai;
        for (int i = 0; i < 20 && !g->over; ++i) {
            ai.playTurn(*g, g->current);
            g->endTurn();
        }
        return saveToString(*g);
    };
    EXPECT_EQ(play(), play());
}

TEST(Game, PreviewVolleyChangesNothing) {
    auto g = test::newGame();
    const std::string before = saveToString(*g);
    const City& cap = test::capitalOf(*g, 0);
    for (const Unit& u : g->units)
        if (u.isOwnedBy(0)) (void)g->previewVolley(u.id(), cap.pos() + P{3, 0});
    EXPECT_EQ(saveToString(*g), before);
}
