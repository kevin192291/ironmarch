#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The first tank: quick and cheap. Opens the way to the Battle Tank.
class LightTank final : public Vehicle {
public:
    LightTank(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_LightTank; }
    UnitRole role() const override { return UnitRole::Tank; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<LightTank>(*this); }
};

}  // namespace im
