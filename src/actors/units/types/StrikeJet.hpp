#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The fastest unit in the game: hits hard anywhere within a 14-tile flight.
class StrikeJet final : public AirUnit {
public:
    StrikeJet(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_StrikeJet; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<StrikeJet>(*this); }
};

}  // namespace im
