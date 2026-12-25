#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// A flying wing nobody sees coming: visible to an enemy only in range of that enemy's Radar.
class StealthBomber final : public AirUnit {
public:
    StealthBomber(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_StealthBomber; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<StealthBomber>(*this); }

    bool isStealth() const override { return true; }
};

}  // namespace im
