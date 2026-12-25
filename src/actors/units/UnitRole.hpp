#pragma once
// What a unit is for. The computer players shop by role ("the best gun we can pay for"), so a new
// kind of unit gets bought as soon as its class says what it does.

#include <cstdint>

namespace im {

enum class UnitRole : uint8_t {
    LineInfantry,  // cheap soldiers: claim cities and hold them
    Scout,         // fast: grabs far-off neutral cities early
    AntiTank,      // for when enemy vehicles are about
    Tank,          // the main attack force
    Gun,           // fires from a distance
    AntiAir,       // shoots aircraft down
    Aircraft,      // strikes from the air
    Transport,     // carries others (the computer players do not use these)
    MineOpener,    // makes a mine ready for work
    Hauler,        // brings in a mine's credits
};

}  // namespace im
