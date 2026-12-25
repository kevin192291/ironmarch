#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Discovers one unit type at once (a "breakthrough": the player picks which), then makes
// research points every turn: more in bigger cities.
class University final : public Building {
public:
    BuildingType type() const override { return B_University; }
    const char* name() const override { return "University"; }
    const char* description() const override {
        return "Discovers a new unit type at once (you pick it), then makes research points every turn.";
    }
    int cost() const override { return 100; }
    Icon icon() const override { return Icon::University; }

    int researchPerTurn(const City& city) const override;  // village 5, town 7, city 9, capital 11
    void onBuilt(Game& game, City& city) const override;
};

}  // namespace im
