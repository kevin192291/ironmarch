#pragma once
// IUnit: what every kind of unit is and can do. The rules (Game), the computer players (Ai) and
// the screen only ask units these questions, so a new kind of unit is a new class and nothing
// else has to learn about it.

#include "core/Geometry.hpp"
#include "actors/units/UnitRole.hpp"
#include "actors/units/UnitStats.hpp"
#include "actors/units/UnitType.hpp"

namespace im {

class Canvas;

class IUnit {
public:
    virtual ~IUnit() = default;

    // --- what kind of unit it is (the same for every unit of one type)
    virtual UnitType type() const = 0;
    virtual const UnitStats& stats() const = 0;
    virtual UnitRole role() const = 0;      // what the computer players buy it for
    virtual bool isVehicle() const = 0;     // has armour (anti-tank weapons hit it harder)
    virtual bool needsFactory() const = 0;  // can only be recruited in a city with a Factory
    virtual bool isRanged() const = 0;      // hits targets more than one tile away
    virtual bool isAir() const = 0;         // flies: crosses any terrain, cannot claim or hold cities
    virtual bool isStealth() const = 0;     // enemies only see it near one of their Radars
    virtual int capacity() const = 0;       // how many ground units it can carry (0 = not a transport)

    virtual bool opensMines() const = 0;    // makes a mine ready for work
    virtual bool haulsFromMines() const = 0;  // brings in the credits of an open mine it is stationed on

    // --- how it fights
    // Can a unit of this kind standing on `from` hit `target`?
    virtual bool canHit(P from, P target) const = 0;
    virtual bool isAntiAir() const = 0;     // its weapons reach aircraft, and nothing else
    // Do its weapons work against a unit of `defender`'s kind? Only anti-air can hit aircraft.
    virtual bool canTarget(const IUnit& defender) const = 0;
    // Its attack strength against `defender` (before health and terrain are counted).
    virtual double attackAgainst(const IUnit& defender) const = 0;
    // Does it strike back when attacked, standing on `self`, by a unit on `attacker`?
    virtual bool canStrikeBack(P self, P attacker) const = 0;
    // Can it still attack after moving in the same turn?
    virtual bool canFireAfterMoving() const = 0;

    // --- how it looks: draws its 32x32 sprite, team colours as the palette's team markers.
    virtual void paint(Canvas& canvas) const = 0;
};

}  // namespace im
