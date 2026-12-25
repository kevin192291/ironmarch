#pragma once

#include "actors/units/Unit.hpp"

namespace im {

// The transport. Ground units board it in a city or in the field, and it sets them down where it flies.
class Galaxy final : public AirUnit {
public:
    Galaxy(int id, int owner, P pos) : AirUnit(id, owner, pos) {}

    UnitType type() const override { return U_Galaxy; }
    UnitRole role() const override { return UnitRole::Transport; }
    const UnitStats& stats() const override;
    void paint(Canvas& canvas) const override;
    std::unique_ptr<Unit> clone() const override { return std::make_unique<Galaxy>(*this); }

    static constexpr int kCapacity = 5;
    int capacity() const override { return kCapacity; }
    bool canTarget(const IUnit&) const override { return false; }  // unarmed
};

}  // namespace im
