#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The main battle tank. Needs the Light Tank first.
class BattleTank final : public Vehicle {
public:
    BattleTank(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_BattleTank; }
    UnitRole role() const override { return UnitRole::Tank; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<BattleTank>(*this); }
};

}  // namespace im
