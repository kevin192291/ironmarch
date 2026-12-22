#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// A rocket truck: the longest reach in the game, 3 to 8 tiles. Needs Artillery first.
class RocketLauncher final : public Gun {
public:
    RocketLauncher(int id, int owner, P pos) : Gun(id, owner, pos) {}

    UnitType type() const override { return U_RocketLauncher; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<RocketLauncher>(*this); }
};

}  // namespace im
