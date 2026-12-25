#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// An armed jeep: the fastest unit, for grabbing far-off neutral cities early.
class Recon final : public Vehicle {
public:
    Recon(int id, int owner, P pos) : Vehicle(id, owner, pos) {}

    UnitType type() const override { return U_Recon; }
    UnitRole role() const override { return UnitRole::Scout; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Recon>(*this); }
};

}  // namespace im
