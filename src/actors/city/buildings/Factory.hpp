#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Lets its city recruit vehicles. Every capital starts with one.
class Factory final : public Building {
public:
    BuildingType type() const override { return B_Factory; }
    const char* name() const override { return "Factory"; }
    const char* description() const override { return "Lets this city build vehicles: jeeps, artillery and tanks."; }
    int cost() const override { return 80; }

    bool allowsVehicles() const override { return true; }
};

}  // namespace im
