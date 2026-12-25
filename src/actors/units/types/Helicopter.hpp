#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// An attack helicopter: slower than the jets, but the cheapest aircraft with real firepower.
class Helicopter final : public AirUnit {
public:
    Helicopter(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_Helicopter; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Helicopter>(*this); }
};

}  // namespace im
