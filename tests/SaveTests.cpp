// Saving and loading.
#include <gtest/gtest.h>

#include "TestHelpers.hpp"
#include "ai/ComputerPlayer.hpp"
#include "save/Save.hpp"

using namespace im;

TEST(Save, RoundTripIsExact) {
    auto g = test::newGame(3);
    ComputerPlayer ai;
    for (int i = 0; i < 12 && !g->over; ++i) {
        ai.playTurn(*g, g->current);
        g->endTurn();
    }
    const std::string a = saveToString(*g);
    Game loaded;
    std::string why;
    ASSERT_TRUE(loadFromString(loaded, a, &why)) << why;
    EXPECT_EQ(saveToString(loaded), a);
}

TEST(Save, LoadedUnitsKeepTheirClassAndState) {
    auto g = test::newGame();
    const City& cap = test::capitalOf(*g, 0);
    Unit& gun = test::place(*g, U_Artillery, 0, cap.pos());
    gun.takeDamage(3);
    gun.markMoved();
    Game loaded;
    ASSERT_TRUE(loadFromString(loaded, saveToString(*g)));
    const Unit* u = loaded.unit(gun.id());
    ASSERT_NE(u, nullptr);
    EXPECT_EQ(u->type(), U_Artillery);
    EXPECT_TRUE(u->isRanged());
    EXPECT_EQ(u->hp(), 7);
    EXPECT_TRUE(u->hasMoved());
}

TEST(Save, RejectsGarbage) {
    Game g;
    std::string why;
    EXPECT_FALSE(loadFromString(g, "not a save file", &why));
    EXPECT_FALSE(why.empty());
}
