#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// Anti-tank soldiers. Their rockets hit vehicles harder (see attackAgainst).
class Bazooka final : public FootSoldier {
public:
    Bazooka(int id, int owner, P pos) : FootSoldier(id, owner, pos) {}

    UnitType type() const override { return U_Bazooka; }
    UnitRole role() const override { return UnitRole::AntiTank; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Bazooka>(*this); }

    // Rockets punch through armour: kAntiArmorPct of the normal attack against vehicles.
    static constexpr int kAntiArmorPct = 160;
    double attackAgainst(const IUnit& defender) const override;
};

}  // namespace im
