#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// Opens mines: it clears the ground on its own tile or beside it. Unarmed.
class Bulldozer final : public Vehicle {
public:
    Bulldozer(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_Bulldozer; }
    UnitRole role() const override { return UnitRole::MineOpener; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Bulldozer>(*this); }

    bool canTarget(const IUnit&) const override { return false; }  // unarmed
    bool opensMines() const override { return true; }
};

}  // namespace im
