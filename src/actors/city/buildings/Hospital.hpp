#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Units in its city heal 5 HP a turn instead of 2, and the ones there when it opens are treated at once.
class Hospital final : public Building {
public:
    BuildingType type() const override { return B_Hospital; }
    const char* name() const override { return "Hospital"; }
    const char* description() const override {
        return "Units in this city heal 5 HP a turn instead of 2, and get treated at once.";
    }
    int cost() const override { return 60; }
    Icon icon() const override { return Icon::Hospital; }

    int healPerTurn() const override { return 5; }
    void onBuilt(Game& game, City& city) const override;
};

}  // namespace im
