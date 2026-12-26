#include "actors/units/Unit.hpp"

#include <algorithm>

#include "actors/units/UnitRoster.hpp"
#include "art/Canvas.hpp"
#include "art/Palette.hpp"

namespace im {

Unit::~Unit() = default;

Unit::Unit(const Unit& other)
    : Actor(other), IUnit(other), hp_(other.hp_), exp_(other.exp_), moved_(other.moved_), done_(other.done_), kills_(other.kills_),
      used_(other.used_) {
    cargo_.reserve(other.cargo_.size());
    for (const auto& u : other.cargo_) cargo_.push_back(u->clone());
}

void Unit::setPos(P p) {
    if (index_) index_->leave(*this);
    Actor::setPos(p);
    if (index_) index_->enter(*this);
}

void Unit::takeDamage(int amount) {
    hp_ = std::max(0, hp_ - amount);
}

void Unit::heal(int amount) {
    hp_ = std::min(kMaxHp, hp_ + amount);
}

void Unit::spendMoves(int points) {
    moved_ = true;
    used_ = std::min(moves(), used_ + points);
}

void Unit::restore(int hp, bool moved, bool done, int kills, int movesUsed) {
    hp_ = hp;
    moved_ = moved;
    done_ = done;
    kills_ = kills;
    used_ = movesUsed < 0 ? (moved ? moves() : 0) : std::min(movesUsed, moves());
}

bool Unit::canHit(P from, P target) const {
    return manhattan(from, target) == 1;
}

// Anti-air weapons reach aircraft and nothing else; everyone else hits only what is on the ground.
bool Unit::canTarget(const IUnit& defender) const {
    return defender.isAir() == isAntiAir();
}

double Unit::attackAgainst(const IUnit&) const {
    return attack();
}

bool Unit::canStrikeBack(P self, P attacker) const {
    return manhattan(self, attacker) == 1;
}

bool AirUnit::canHit(P from, P target) const {
    return manhattan(from, target) <= 1;
}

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
