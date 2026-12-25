#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// Hauls the credits a mine makes: stationed on an open mine, it brings them in every turn. Unarmed.
class Truck final : public Vehicle {
public:
    Truck(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_Truck; }
    UnitRole role() const override { return UnitRole::Hauler; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Truck>(*this); }

    bool canTarget(const IUnit&) const override { return false; }  // unarmed
    bool haulsFromMines() const override { return true; }
};

}  // namespace im
