#pragma once
// Pathfinder: works out where a unit can go with the movement it has. The rules of getting about are all here:
// what blocks the way, what each step costs, and where a unit may stop.

#include <cstdint>
#include <vector>

#include "game/MoveMap.hpp"

namespace im {

class Game;
class Unit;

class Pathfinder {
public:
    explicit Pathfinder(const Game& game) : game_(game) {}

    // Everywhere `unit` can get to from a tile with so many movement points.
    MoveMap reach(const Unit& unit, P from, int points) const;

private:
    // Who stands on a tile, as bits.
    enum : uint8_t { Own = 1, FoeGround = 2, FoeAir = 4, Transport = 8 };
    using Occupants = std::vector<uint8_t>;  // by slot of the MoveMap

    Occupants whoIsWhere(const Unit& unit, const MoveMap& area) const;
    void spread(MoveMap& map, const Unit& unit, P from, int points, const Occupants& occupants) const;
    bool mayStop(const Unit& unit, P tile, uint8_t occupants) const;

    const Game& game_;
};

}  // namespace im
