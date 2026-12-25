// Checks on every kind of unit and building in the catalogs, so that a new one that forgets something is
// caught here and not in the middle of a game. Also the pieces the rules are made of: Player and Pathfinder.
#include <gtest/gtest.h>

#include <map>
#include <set>
#include <utility>

#include "TestHelpers.hpp"
#include "game/Pathfinder.hpp"

using namespace im;

TEST(EveryUnit, HasARoleThatFitsIt) {
    for (int t = 0; t < U_Count; ++t) {
        const Unit& u = unitKind(t);
        SCOPED_TRACE(u.name());
        EXPECT_EQ(u.isAntiAir(), u.role() == UnitRole::AntiAir);
        EXPECT_EQ(u.capacity() > 0, u.role() == UnitRole::Transport);
        EXPECT_EQ(u.opensMines(), u.role() == UnitRole::MineOpener);
        EXPECT_EQ(u.haulsFromMines(), u.role() == UnitRole::Hauler);
        if (u.role() == UnitRole::Aircraft) {
            EXPECT_TRUE(u.isAir());
        }
        if (u.role() == UnitRole::Gun) {
            EXPECT_TRUE(u.isRanged());
        }
        if (u.role() == UnitRole::LineInfantry) {
            EXPECT_FALSE(u.needsFactory());
        }
    }
}

TEST(EveryUnit, HasItsOwnPlaceInTheResearchWindow) {
    std::map<std::pair<int, int>, std::string> places;
    for (int t = 0; t < U_Count; ++t) {
        const UnitStats& s = unitKind(t).stats();
        if (s.researchColumn < 0) continue;  // the window finds a free one
        const auto [there, isFree] = places.insert({{s.researchColumn, s.researchRow}, unitKind(t).name()});
        EXPECT_TRUE(isFree) << unitKind(t).name() << " and " << there->second << " share a place";
        EXPECT_LT(s.researchColumn, 4) << unitKind(t).name();
        EXPECT_LT(s.researchRow, 5) << unitKind(t).name();
    }
    EXPECT_LE(U_Count, 4 * 5) << "the research window has no room for more units";
}

TEST(EveryUnit, CanBeResearchedInTheEnd) {
    Player p;
    for (int t = 0; t < U_Count; ++t)
        if (unitKind(t).knownFromStart()) p.learn(t);
    for (p.pickResearch(); p.research >= 0; p.pickResearch()) p.learn(p.research);
    for (int t = 0; t < U_Count; ++t) EXPECT_TRUE(p.knows(t)) << unitKind(t).name();
}

TEST(EveryBuilding, HasAnIconOfItsOwn) {
    std::set<Icon> icons;
    for (int b = 0; b < B_Count; ++b) EXPECT_TRUE(icons.insert(buildingKind(b).icon()).second) << buildingKind(b).name();
}

TEST(PlayerResearch, KeepsWhatThePlayerChose) {
    Player p;
    for (int t = 0; t < U_Count; ++t)
        if (unitKind(t).knownFromStart()) p.learn(t);
    p.pickResearch();
    int other = -1;
    for (int t = 0; t < U_Count; ++t)
        if (t != p.research && p.canResearch(t)) other = t;
    ASSERT_GE(other, 0);
    p.research = other;
    p.pickResearch();
    EXPECT_EQ(p.research, other);
    p.learn(other);
    EXPECT_FALSE(p.canResearch(other));
    EXPECT_EQ(p.research, -1);
}

TEST(PlayerResearch, NeedsWhatComesBefore) {
    const Player beginner;
    for (int t = 0; t < U_Count; ++t)
        if (unitKind(t).prerequisite() >= 0) {
            EXPECT_FALSE(beginner.canResearch(t)) << unitKind(t).name();
        }
}

TEST(Pathfinder, GoesNoFurtherThanThePointsAllow) {
    const auto g = test::newGame();
    for (const Unit& u : g->units) {
        const MoveMap stay = Pathfinder(*g).reach(u, u.pos(), 0);
        EXPECT_TRUE(stay.stops().empty());
        const MoveMap far = Pathfinder(*g).reach(u, u.pos(), 6);
        for (P p : far.stops()) {
            const std::vector<P> path = far.path(p);
            EXPECT_LE(far.costTo(p), 6);
            ASSERT_GE(path.size(), 2u);
            EXPECT_EQ(path.front(), u.pos());
            EXPECT_EQ(path.back(), p);
            for (size_t i = 1; i < path.size(); ++i) EXPECT_EQ(manhattan(path[i - 1], path[i]), 1);
        }
    }
}
