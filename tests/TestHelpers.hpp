#pragma once
// Small helpers for setting up games in tests.

#include <memory>
#include <utility>

#include "game/Game.hpp"

namespace im::test {

// A new two-empire game with no human players, ready on player 0's first turn.
std::unique_ptr<Game> newGame(uint64_t seed = 1);

// Player `pid`'s starting capital.
City& capitalOf(Game& g, int pid);

// A land tile next to `p` with no city and no unit on it, or kNoPos.
P freeLandBeside(const Game& g, P p);

// Two free land tiles side by side (no cities, no units).
std::pair<P, P> freeNeighbours(const Game& g);

// Puts a new unit on the map (no checks: tests set up any position they like).
Unit& place(Game& g, int type, int owner, P pos);

}  // namespace im::test
