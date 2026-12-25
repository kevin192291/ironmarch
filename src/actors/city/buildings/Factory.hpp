#pragma once

#include "actors/city/Building.hpp"

namespace im {

// Lets its city recruit vehicles and aircraft. Every capital starts with one.
class Factory final : public Building {
public:
    BuildingType type() const override { return B_Factory; }
    const char* name() const override { return "Factory"; }
    const char* description() const override { return "Lets this city build vehicles and aircraft."; }
    int cost() const override { return 80; }
    Icon icon() const override { return Icon::Factory; }

    bool allowsVehicles() const override { return true; }
};

}  // namespace im
