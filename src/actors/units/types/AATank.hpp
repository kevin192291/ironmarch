#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// A tracked anti-air gun: the only unit whose weapons reach aircraft. It can move and fire in
// the same turn, and fires back at aircraft that attack it. Helpless against ground units.
class AATank final : public Vehicle {
public:
    AATank(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_AATank; }
    UnitRole role() const override { return UnitRole::AntiAir; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<AATank>(*this); }

    bool isRanged() const override { return true; }
    bool canHit(P from, P target) const override;  // a round area, its own tile included
    bool isAntiAir() const override { return true; }
    bool canStrikeBack(P self, P attacker) const override { return canHit(self, attacker); }
};

}  // namespace im
