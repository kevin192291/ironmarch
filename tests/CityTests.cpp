// Cities and their buildings.
#include <gtest/gtest.h>

#include "actors/city/BuildingCatalog.hpp"
#include "actors/city/City.hpp"

using namespace im;

TEST(BuildingCatalog, HasOneClassPerTypeInOrder) {
    ASSERT_EQ(BuildingCatalog::instance().size(), B_Count);
    for (int b = 0; b < B_Count; ++b) EXPECT_EQ(buildingKind(b).type(), b) << buildingKind(b).name();
}

TEST(City, StartsNeutralWithNoBuildings) {
    const City c(3, "Testford", {4, 5}, 2);
    EXPECT_EQ(c.id(), 3);
    EXPECT_EQ(c.name(), "Testford");
    EXPECT_TRUE(c.isNeutral());
    EXPECT_EQ(c.buildingCount(), 0);
    EXPECT_STREQ(c.sizeName(), "Town");
}

TEST(City, TaxGrowsWithSize) {
    EXPECT_EQ(City(0, "a", {0, 0}, 1).tax(), 6);
    EXPECT_EQ(City(0, "a", {0, 0}, 2).tax(), 10);
    EXPECT_EQ(City(0, "a", {0, 0}, 3).tax(), 14);
    EXPECT_EQ(City(0, "a", {0, 0}, 4).tax(), 20);
}

TEST(City, CapitalStartsWithAFactory) {
    City c(0, "Home", {0, 0}, 4);
    EXPECT_FALSE(c.canRecruitVehicles());
    c.foundCapital(2);
    EXPECT_EQ(c.owner(), 2);
    EXPECT_TRUE(c.isCapital());
    EXPECT_TRUE(c.has(B_Factory));
    EXPECT_TRUE(c.canRecruitVehicles());
}

TEST(Buildings, BankAddsHalfTheTaxRoundedUp) {
    City c(0, "a", {0, 0}, 3);  // tax 14
    c.addBuilding(B_Bank);
    EXPECT_EQ(c.tax(), 14 + 7);
    City v(0, "v", {0, 0}, 1);  // tax 6... rounds (6 + 1) / 2 = 3
    v.addBuilding(B_Bank);
    EXPECT_EQ(v.tax(), 9);
}

TEST(Buildings, UniversityResearchGrowsWithSize) {
    City c(0, "a", {0, 0}, 1);
    EXPECT_EQ(c.research(), 0);
    c.addBuilding(B_University);
    EXPECT_EQ(c.research(), 5);
    City big(0, "b", {0, 0}, 4);
    big.addBuilding(B_University);
    EXPECT_EQ(big.research(), 11);
}

TEST(Buildings, BunkerAddsDefence) {
    City c(0, "a", {0, 0}, 2);
    EXPECT_EQ(c.defensePct(), City::kDefensePct);
    c.addBuilding(B_Bunker);
    EXPECT_EQ(c.defensePct(), City::kDefensePct + 40);
}

TEST(Buildings, HospitalHealsFaster) {
    City c(0, "a", {0, 0}, 2);
    EXPECT_EQ(c.healPerTurn(), City::kHealPerTurn);
    c.addBuilding(B_Hospital);
    EXPECT_EQ(c.healPerTurn(), 5);
}

TEST(Buildings, ListedInTypeOrder) {
    City c(0, "a", {0, 0}, 2);
    c.addBuilding(B_Hospital);
    c.addBuilding(B_Factory);
    const auto list = c.buildings();
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0]->type(), B_Factory);
    EXPECT_EQ(list[1]->type(), B_Hospital);
}
