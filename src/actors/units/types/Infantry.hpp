#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// Cheap riflemen: the first unit every empire has. Slow, but they walk over mountains.
class Infantry final : public FootSoldier {
public:
    Infantry(int id, int owner, P pos) : FootSoldier(id, owner, pos) {}

    UnitType type() const override { return U_Infantry; }
    UnitRole role() const override { return UnitRole::LineInfantry; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Infantry>(*this); }
};

}  // namespace im
