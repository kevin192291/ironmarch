#pragma once
// Unit: the base class of every unit on the map. It is an Actor (it has an id, an owner and a
// position) and an IUnit (it can answer the rules' questions). It keeps what changes during
// a game: health, whether it has moved, kills. Each kind of unit is a subclass:
//
//   Actor
//    └─ Unit (+ IUnit)
//        ├─ FootSoldier .......... Infantry, Bazooka
//        ├─ Vehicle .............. Recon, LightTank, BattleTank, HeavyTank, AATank,
//        │   │                    Truck, Bulldozer
//        │   └─ Gun .............. Artillery, RocketLauncher
//        └─ AirUnit .............. Drone, Helicopter, LightJet, StrikeJet, Warthog, StealthBomber, Galaxy
//
// To add a kind of unit, see docs/ARCHITECTURE.md ("Adding a unit").

#include <memory>
#include <string>
#include <vector>

#include "actors/Actor.hpp"
#include "actors/units/IUnit.hpp"

namespace im {

class UnitIndex;

class Unit : public Actor, public IUnit {
public:
    ~Unit() override;

    // A copy of this unit, of the same class. The game copies whole boards to try plans out.
    virtual std::unique_ptr<Unit> clone() const = 0;

    std::string name() const override { return stats().name; }

    // Moving a unit keeps the roster's index of who stands where up to date.
    void setPos(P p);
    void setOwner(int) = delete;  // units never change sides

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
    double exp() const { return exp_; }
    bool isHurt() const { return hp_ < kMaxHp; }
    bool hasMoved() const { return moved_; }  // has left its tile this turn
    int movesUsed() const { return used_; }   // movement points spent this turn
    int movesLeft() const { return moves() - used_; }
    bool isDone() const { return done_; }     // has finished for this turn
    int kills() const { return kills_; }
    // How well it holds a tile: defence scaled by health. The strongest unit is drawn on top.
    int holdStrength() const { return defense() * hp_; }

    void takeDamage(int amount);
    void heal(int amount);  // never above kMaxHp
    // Its movement for this turn is over.
    void markMoved() {
        moved_ = true;
        used_ = moves();
    }
    // It moved: that costs `points`, and it can go on with what is left.
    void spendMoves(int points);
    void finish() { done_ = true; }  // no more orders this turn
    void resume() { done_ = false; }  // it may go on after all, with the points it has left
    void readyForTurn() {
        moved_ = false;
        done_ = false;
        used_ = 0;
    }
    void addKill() { ++kills_; }
    void addExp() { exp_ = exp_ + 0.2; }
    // For loading saved games: the whole state at once. movesUsed -1: all of them if it has moved.
    void restore(int hp, bool moved, bool done, int kills, int movesUsed = -1);

    // ---- what it carries (transports only). Units aboard are not on the map: the transport
    // owns them, so they move with it, are copied with it and are lost with it.
    using Cargo = std::vector<std::unique_ptr<Unit>>;
    const Cargo& cargo() const { return cargo_; }
    Cargo& cargo() { return cargo_; }
    int room() const { return capacity() - static_cast<int>(cargo_.size()); }

    // Must stand still to fire: ranged, and cannot move and attack in one turn.
    bool isGun() const { return isRanged() && !canFireAfterMoving(); }

    // ---- IUnit, as most units do it: hit the four tiles beside you, at full strength, and
    // strike back at anyone who attacks from beside you. Subclasses override what differs.
    bool isRanged() const override { return false; }
    bool isAir() const override { return false; }
    bool isStealth() const override { return false; }
    bool isAntiAir() const override { return false; }
    int capacity() const override { return 0; }
    bool opensMines() const override { return false; }
    bool haulsFromMines() const override { return false; }
    bool canHit(P from, P target) const override;
    bool canTarget(const IUnit& defender) const override;
    double attackAgainst(const IUnit& defender) const override;
    bool canStrikeBack(P self, P attacker) const override;
    bool canFireAfterMoving() const override { return true; }

    // Its 32x32 sprite: paint() plus the dark outline every sprite gets.
    Canvas sprite() const;

protected:
    Unit(int id, int owner, P pos) : Actor(id, owner, pos) {}
    Unit(const Unit& other);  // copies the units aboard too
    Unit& operator=(const Unit&) = delete;

private:
    friend class UnitIndex;
    UnitIndex* index_ = nullptr;  // of the roster it is in, if any
    long long seq_ = 0;           // its place in the roster's order

    int hp_ = kMaxHp;
    double exp_ = 0;
    bool moved_ = false;
    bool done_ = false;
    int kills_ = 0;
    int used_ = 0;
    Cargo cargo_;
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
    UnitRole role() const override { return UnitRole::Gun; }
    bool isRanged() const override { return true; }
    bool canHit(P from, P target) const override;
    bool canStrikeBack(P, P) const override { return false; }
    bool canFireAfterMoving() const override { return false; }

protected:
    using Vehicle::Vehicle;
};

// Aircraft. They fly over any terrain, water and enemy units, and hit ground units on the tiles
// beside them (or right below). Only anti-air can hit them. They cannot claim or hold a city,
// and get no cover from terrain. Built in a city with a Factory.
class AirUnit : public Unit {
public:
    UnitRole role() const override { return UnitRole::Aircraft; }
    bool isVehicle() const override { return false; }
    bool needsFactory() const override { return true; }
    bool isAir() const override { return true; }
    bool canHit(P from, P target) const override;
    bool canStrikeBack(P self, P attacker) const override { return canHit(self, attacker); }

protected:
    using Unit::Unit;
};

}  // namespace im
