// The roster that owns a game's units.
#include <gtest/gtest.h>

#include "actors/units/UnitCatalog.hpp"
#include "actors/units/UnitRoster.hpp"

using namespace im;

namespace {
UnitRoster threeUnits() {
    UnitRoster r;
    r.add(UnitCatalog::instance().create(U_Infantry, 1, 0, {0, 0}));
    r.add(UnitCatalog::instance().create(U_Artillery, 2, 0, {1, 0}));
    r.add(UnitCatalog::instance().create(U_Recon, 3, 1, {2, 0}));
    return r;
}
}  // namespace

TEST(UnitRoster, FindsById) {
    UnitRoster r = threeUnits();
    ASSERT_NE(r.find(2), nullptr);
    EXPECT_EQ(r.find(2)->type(), U_Artillery);
    EXPECT_EQ(r.find(99), nullptr);
}

TEST(UnitRoster, RemovingKeepsTheOrder) {
    UnitRoster r = threeUnits();
    r.remove(2);
    ASSERT_EQ(r.size(), 2u);
    EXPECT_EQ(r[0].id(), 1);
    EXPECT_EQ(r[1].id(), 3);
}

TEST(UnitRoster, RemoveIf) {
    UnitRoster r = threeUnits();
    r.removeIf([](const Unit& u) { return u.isOwnedBy(0); });
    ASSERT_EQ(r.size(), 1u);
    EXPECT_EQ(r[0].id(), 3);
}

TEST(UnitRoster, IteratesAsUnits) {
    const UnitRoster r = threeUnits();
    int sum = 0;
    for (const Unit& u : r) sum += u.id();
    EXPECT_EQ(sum, 6);
}

TEST(UnitRoster, CopiesAreSeparateAndKeepEachClass) {
    UnitRoster a = threeUnits();
    UnitRoster b = a;
    b.find(1)->takeDamage(5);
    EXPECT_EQ(a.find(1)->hp(), kMaxHp);
    EXPECT_EQ(b.find(1)->hp(), kMaxHp - 5);
    EXPECT_TRUE(b.find(2)->isRanged());  // still Artillery
}
