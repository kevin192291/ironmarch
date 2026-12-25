#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The flying tank: the slowest jet, the toughest aircraft, and a cannon for a nose.
class Warthog final : public AirUnit {
public:
    Warthog(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_Warthog; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Warthog>(*this); }
};

}  // namespace im
