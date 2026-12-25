#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Half as much tax again from its city (rounded up), and the first payment the moment it is built.
class Bank final : public Building {
public:
    BuildingType type() const override { return B_Bank; }
    const char* name() const override { return "Bank"; }
    const char* description() const override { return "+50% tax income from this city, starting now."; }
    int cost() const override { return 90; }
    Icon icon() const override { return Icon::Bank; }

    int extraTax(int baseTax) const override { return (baseTax + 1) / 2; }
    void onBuilt(Game& game, City& city) const override;
};

}  // namespace im
