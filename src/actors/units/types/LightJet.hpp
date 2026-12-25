#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// A small attack jet: faster than the Helicopter and hits a little harder.
class LightJet final : public AirUnit {
public:
    LightJet(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_LightJet; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<LightJet>(*this); }
};

}  // namespace im
