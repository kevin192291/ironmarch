#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Shows its owner the stealth aircraft near its city, so AA Tanks can shoot at them.
class Radar final : public Building {
public:
    static constexpr int kRange = 8;  // tiles, straight-line

    BuildingType type() const override { return B_Radar; }
    const char* name() const override { return "Radar"; }
    const char* description() const override { return "Reveals enemy stealth aircraft within 8 tiles of this city."; }
    int cost() const override { return 60; }
    Icon icon() const override { return Icon::Radar; }

    int radarRange() const override { return kRange; }
};

}  // namespace im
