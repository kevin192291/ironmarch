#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The strongest unit. Needs the Battle Tank first.
class HeavyTank final : public Vehicle {
public:
    HeavyTank(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_HeavyTank; }
    UnitRole role() const override { return UnitRole::Tank; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<HeavyTank>(*this); }
};

}  // namespace im
