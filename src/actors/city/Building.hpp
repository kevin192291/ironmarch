#pragma once
// Building: something a city can build once. Buildings change what their city gives its owner
// (each one overrides the effects it has) and may do something the moment they are built.
//
//   Building
//    ├─ Factory     lets the city recruit vehicles
//    ├─ Bank        +50% tax
//    ├─ University  discovers a unit at once, then research points every turn
//    ├─ Bunker      +40% defence for the units inside
//    └─ Hospital    units inside heal faster, and are treated at once
//
// A building has no state of its own (a city only records which kinds it has), so there is one
// object per kind, in the BuildingCatalog.

#include "actors/city/BuildingType.hpp"

namespace im {

class City;
class Game;

class Building {
public:
    virtual ~Building();

    virtual BuildingType type() const = 0;
    virtual const char* name() const = 0;
    virtual const char* description() const = 0;  // for the City window
    virtual int cost() const = 0;

    // ---- what it adds to its city (nothing, unless a subclass says otherwise)
    // Extra credits a turn, given the city's tax before buildings.
    virtual int extraTax(int baseTax) const;
    // Research points a turn.
    virtual int researchPerTurn(const City& city) const;
    // Extra defence, in percent, for the units in the city.
    virtual int defenseBonusPct() const;
    // HP a unit in the city heals each turn (0 = the city's normal rate).
    virtual int healPerTurn() const;
    // Can the city recruit vehicles?
    virtual bool allowsVehicles() const;

    // Called once, right after the city builds it.
    virtual void onBuilt(Game& game, City& city) const;

protected:
    Building() = default;
};

}  // namespace im
