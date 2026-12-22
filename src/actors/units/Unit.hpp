#pragma once
// Unit: the base class of every unit on the map. It is an Actor (it has an id, an owner and a
// position) and an IUnit (it can answer the rules' questions). It keeps what changes during
// a game: health, whether it has moved, kills. Each kind of unit is a subclass:
//
//   Actor
//    └─ Unit (+ IUnit)
//        ├─ FootSoldier .......... Infantry, Bazooka
//        └─ Vehicle .............. Recon, LightTank, BattleTank, HeavyTank
//            └─ Gun .............. Artillery, RocketLauncher
//
// To add a kind of unit, see docs/ARCHITECTURE.md ("Adding a unit").

#include <memory>
#include <string>

#include "actors/Actor.hpp"
#include "actors/units/IUnit.hpp"

namespace im {

class Unit : public Actor, public IUnit {
public:
    ~Unit() override;

    // A copy of this unit, of the same class. The game copies whole boards to try plans out.
    virtual std::unique_ptr<Unit> clone() const = 0;

    std::string name() const override { return stats().name; }

    // ---- the numbers of its kind (shorthands for stats())
    const char* description() const { return stats().description; }
    int cost() const { return stats().cost; }
    int moves() const { return stats().moves; }
    MoveClass moveClass() const { return stats().moveClass; }
    int attack() const { return stats().attack; }
    int defense() const { return stats().defense; }
    int minRange() const { return stats().minRange; }
    int maxRange() const { return stats().maxRange; }
    int researchCost() const { return stats().researchCost; }
    int prerequisite() const { return stats().prerequisite; }
    bool knownFromStart() const { return stats().researchCost <= 0; }

    // ---- its state
    int hp() const { return hp_; }
    bool isHurt() const { return hp_ < kMaxHp; }
    bool hasMoved() const { return moved_; }  // has used its move this turn
    bool isDone() const { return done_; }     // has finished for this turn
    int kills() const { return kills_; }
    // How well it holds a tile: defence scaled by health. The strongest unit is drawn on top.
    int holdStrength() const { return defense() * hp_; }

    void takeDamage(int amount);
    void heal(int amount);  // never above kMaxHp
    void markMoved() { moved_ = true; }
    void finish() { done_ = true; }  // no more orders this turn
    void readyForTurn() {
        moved_ = false;
        done_ = false;
    }
    void addKill() { ++kills_; }
    // For loading saved games: the whole state at once.
    void restore(int hp, bool moved, bool done, int kills);

    // ---- IUnit, as most units do it: hit the four tiles beside you, at full strength, and
    // strike back at anyone who attacks from beside you. Subclasses override what differs.
    bool isRanged() const override { return false; }
    bool canHit(P from, P target) const override;
    double attackAgainst(const IUnit& defender) const override;
    bool canStrikeBack(P self, P attacker) const override;
    bool canFireAfterMoving() const override { return true; }

    // Its 32x32 sprite: paint() plus the dark outline every sprite gets.
    Canvas sprite() const;

protected:
    Unit(int id, int owner, P pos) : Actor(id, owner, pos) {}
    Unit(const Unit&) = default;
    Unit& operator=(const Unit&) = default;

private:
    int hp_ = kMaxHp;
    bool moved_ = false;
    bool done_ = false;
    int kills_ = 0;
};

// Units on foot. Anyone can recruit them, no Factory needed.
class FootSoldier : public Unit {
public:
    bool isVehicle() const override { return false; }
    bool needsFactory() const override { return false; }

protected:
    using Unit::Unit;
};

// Units with wheels or tracks. Built in a city with a Factory; anti-tank weapons hit them harder.
class Vehicle : public Unit {
public:
    bool isVehicle() const override { return true; }
    bool needsFactory() const override { return true; }

protected:
    using Unit::Unit;
};

// Guns fire from where they stand at targets between minRange and maxRange tiles away (a round
// area: see canHit). They cannot move and fire in the same turn, and cannot strike back.
class Gun : public Vehicle {
public:
    bool isRanged() const override { return true; }
    bool canHit(P from, P target) const override;
    bool canStrikeBack(P, P) const override { return false; }
    bool canFireAfterMoving() const override { return false; }

protected:
    using Vehicle::Vehicle;
};

}  // namespace im
