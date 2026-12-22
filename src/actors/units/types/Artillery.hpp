#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// A tracked gun. Shells targets 2 to 6 tiles away; weak if caught up close.
class Artillery final : public Gun {
public:
    Artillery(int id, int owner, P pos) : Gun(id, owner, pos) {}

    UnitType type() const override { return U_Artillery; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Artillery>(*this); }
};

}  // namespace im
