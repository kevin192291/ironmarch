#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The cheapest aircraft: harasses weak units, dies to the first AA shot.
class Drone final : public AirUnit {
public:
    Drone(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_Drone; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Drone>(*this); }
};

}  // namespace im
