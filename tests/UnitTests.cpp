// The unit classes: what each kind is, how it fights, and how it is created and copied.
#include <gtest/gtest.h>

#include "actors/units/UnitCatalog.hpp"
#include "actors/units/types/Bazooka.hpp"
#include "art/Canvas.hpp"
#include "art/Palette.hpp"

using namespace im;

TEST(UnitCatalog, HasOneClassPerTypeInOrder) {
    const UnitCatalog& cat = UnitCatalog::instance();
    ASSERT_EQ(cat.size(), U_Count);
    for (int t = 0; t < U_Count; ++t) EXPECT_EQ(cat.kind(t).type(), t) << cat.kind(t).name();
}

TEST(UnitCatalog, RejectsUnknownTypes) {
    EXPECT_THROW(unitKind(-1), std::out_of_range);
    EXPECT_THROW(unitKind(U_Count), std::out_of_range);
}

TEST(UnitCatalog, CreatesAFreshUnit) {
    const auto u = UnitCatalog::instance().create(U_LightTank, 42, 3, {5, 6});
    EXPECT_EQ(u->type(), U_LightTank);
    EXPECT_EQ(u->id(), 42);
    EXPECT_EQ(u->owner(), 3);
    EXPECT_EQ(u->pos(), (P{5, 6}));
    EXPECT_EQ(u->hp(), kMaxHp);
    EXPECT_FALSE(u->hasMoved());
    EXPECT_FALSE(u->isDone());
    EXPECT_EQ(u->name(), "Light Tank");
}

TEST(Units, VehiclesAreExactlyTheUnitsOnWheelsOrTracks) {
    for (int t = 0; t < U_Count; ++t) {
        const Unit& k = unitKind(t);
        EXPECT_EQ(k.isVehicle(), k.moveClass() != MC_Foot && !k.isAir()) << k.name();
        EXPECT_EQ(k.isAir(), k.moveClass() == MC_Air) << k.name();
        EXPECT_EQ(k.needsFactory(), k.moveClass() != MC_Foot) << k.name();
    }
}

TEST(Units, StatsAreSane) {
    for (int t = 0; t < U_Count; ++t) {
        const Unit& k = unitKind(t);
        EXPECT_GT(k.cost(), 0) << k.name();
        EXPECT_GT(k.moves(), 0) << k.name();
        EXPECT_EQ(k.attack() > 0, k.capacity() == 0 && !k.opensMines() && !k.haulsFromMines()) << k.name();  // transports and workers are unarmed
        EXPECT_GT(k.defense(), 0) << k.name();
        EXPECT_LE(k.minRange(), k.maxRange()) << k.name();
        EXPECT_EQ(k.isRanged(), k.maxRange() > 1) << k.name();
        if (k.prerequisite() >= 0) {
            EXPECT_LT(k.prerequisite(), U_Count) << k.name();
            EXPECT_GT(k.researchCost(), 0) << k.name() << " has a prerequisite, so it must be researched";
        }
    }
}

TEST(Units, MeleeUnitsHitOnlyTheFourNeighbours) {
    const Unit& tank = unitKind(U_BattleTank);
    EXPECT_TRUE(tank.canHit({5, 5}, {5, 4}));
    EXPECT_TRUE(tank.canHit({5, 5}, {6, 5}));
    EXPECT_FALSE(tank.canHit({5, 5}, {6, 6}));  // diagonal
    EXPECT_FALSE(tank.canHit({5, 5}, {5, 7}));
    EXPECT_TRUE(tank.canStrikeBack({5, 5}, {4, 5}));
    EXPECT_TRUE(tank.canFireAfterMoving());
}

TEST(Units, ArtilleryFiresFromTwoToSixTiles) {
    const Unit& gun = unitKind(U_Artillery);
    ASSERT_TRUE(gun.isRanged());
    EXPECT_FALSE(gun.canHit({10, 10}, {11, 10}));  // too close
    EXPECT_TRUE(gun.canHit({10, 10}, {12, 10}));
    EXPECT_TRUE(gun.canHit({10, 10}, {16, 10}));
    EXPECT_FALSE(gun.canHit({10, 10}, {17, 10}));  // too far
    EXPECT_TRUE(gun.canHit({10, 10}, {14, 14}));   // diagonal, within the round area
    EXPECT_FALSE(gun.canStrikeBack({10, 10}, {11, 10}));
    EXPECT_FALSE(gun.canFireAfterMoving());
}

TEST(Units, RocketLauncherReachesFurtherAndNeedsArtilleryFirst) {
    const Unit& rockets = unitKind(U_RocketLauncher);
    EXPECT_FALSE(rockets.canHit({10, 10}, {12, 10}));
    EXPECT_TRUE(rockets.canHit({10, 10}, {18, 10}));
    EXPECT_EQ(rockets.prerequisite(), U_Artillery);
}

TEST(Units, BazookaHitsVehiclesHarder) {
    const Unit& bazooka = unitKind(U_Bazooka);
    EXPECT_DOUBLE_EQ(bazooka.attackAgainst(unitKind(U_Infantry)), bazooka.attack());
    EXPECT_DOUBLE_EQ(bazooka.attackAgainst(unitKind(U_LightTank)), bazooka.attack() * Bazooka::kAntiArmorPct / 100.0);
    // Everyone else hits every target the same.
    EXPECT_DOUBLE_EQ(unitKind(U_Infantry).attackAgainst(unitKind(U_LightTank)), unitKind(U_Infantry).attack());
}

TEST(Units, DamageAndHealingStayInRange) {
    auto u = UnitCatalog::instance().create(U_Infantry, 1, 0, {0, 0});
    u->takeDamage(4);
    EXPECT_EQ(u->hp(), 6);
    EXPECT_TRUE(u->isHurt());
    u->heal(100);
    EXPECT_EQ(u->hp(), kMaxHp);
    u->takeDamage(100);
    EXPECT_EQ(u->hp(), 0);
}

TEST(Units, TurnFlagsReset) {
    auto u = UnitCatalog::instance().create(U_Recon, 1, 0, {0, 0});
    u->markMoved();
    u->finish();
    EXPECT_TRUE(u->hasMoved());
    EXPECT_TRUE(u->isDone());
    u->readyForTurn();
    EXPECT_FALSE(u->hasMoved());
    EXPECT_FALSE(u->isDone());
}

TEST(Units, CloneKeepsClassAndState) {
    auto u = UnitCatalog::instance().create(U_Artillery, 7, 1, {3, 4});
    u->takeDamage(3);
    u->markMoved();
    u->addKill();
    const std::unique_ptr<Unit> c = u->clone();
    EXPECT_EQ(c->type(), U_Artillery);
    EXPECT_TRUE(c->isRanged());  // still a Gun, not a plain Unit
    EXPECT_EQ(c->id(), 7);
    EXPECT_EQ(c->hp(), 7);
    EXPECT_TRUE(c->hasMoved());
    EXPECT_EQ(c->kills(), 1);
}

TEST(Units, EverySpriteHasTeamColouredParts) {
    for (int t = 0; t < U_Count; ++t) {
        const Canvas c = unitKind(t).sprite();
        int team = 0;
        for (int y = 0; y < c.height(); ++y)
            for (int x = 0; x < c.width(); ++x) team += c.get(x, y) == palette::kTeam ? 1 : 0;
        EXPECT_GT(team, 10) << unitKind(t).name() << " would look the same for every player";
    }
}
