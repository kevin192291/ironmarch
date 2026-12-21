#pragma once

#include "Game.hpp"

namespace im {

// Does one step of a computer player's turn: one unit's move or attack, or (when every
// unit is finished) its city purchases. Returns false once there is nothing left to do;
// the caller then ends the turn. One step at a time lets the screen animate each move.
bool aiStep(Game& g, int pid);

// A whole computer turn without animation (tests and tools).
void aiPlayTurn(Game& g, int pid);

}  // namespace im
