#include "actors/units/Unit.hpp"

#include <algorithm>

#include "art/Canvas.hpp"
#include "art/Palette.hpp"

namespace im {

Unit::~Unit() = default;

void Unit::takeDamage(int amount) { hp_ = std::max(0, hp_ - amount); }

void Unit::heal(int amount) { hp_ = std::min(kMaxHp, hp_ + amount); }

void Unit::restore(int hp, bool moved, bool done, int kills) {
    hp_ = hp;
    moved_ = moved;
    done_ = done;
    kills_ = kills;
}

bool Unit::canHit(P from, P target) const { return manhattan(from, target) == 1; }

double Unit::attackAgainst(const IUnit&) const { return attack(); }

bool Unit::canStrikeBack(P self, P attacker) const { return manhattan(self, attacker) == 1; }

Canvas Unit::sprite() const {
    Canvas c;
    paint(c);
    c.outline(palette::kOutline);
    return c;
}

bool Gun::canHit(P from, P target) const {
    // A round area: inside the circle of maxRange (a little generous, so the edge is not
    // ragged), outside the circle of minRange.
    const int d2 = distSq(from, target);
    return d2 >= minRange() * minRange() && d2 <= maxRange() * maxRange() + maxRange();
}

}  // namespace im
