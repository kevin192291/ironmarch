#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Fortifications: the units in its city defend 40% better, on top of the city's own bonus.
class Bunker final : public Building {
public:
    BuildingType type() const override { return B_Bunker; }
    const char* name() const override { return "Bunker"; }
    const char* description() const override { return "+40% more defence for the units in this city."; }
    int cost() const override { return 50; }
    Icon icon() const override { return Icon::Bunker; }

    int defenseBonusPct() const override { return 40; }
};

}  // namespace im
