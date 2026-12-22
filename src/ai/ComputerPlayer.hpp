#pragma once
// ComputerPlayer: the AI. It plays a computer empire's turn one step at a time: each step moves
// or attacks with one unit, and when every unit is finished it does the city purchases. One
// object can play every computer empire in a game; it remembers its plan for the turn in
// progress (which neutral cities its units are already heading for, whether it has shopped).

#include <set>

#include "game/Game.hpp"

namespace im {

class ComputerPlayer {
public:
    // One step of `pid`'s turn. Returns false once there is nothing left to do; the caller then
    // ends the turn. One step at a time lets the screen animate each move.
    bool step(Game& game, int pid);

    // A whole turn without animation (tests and tools).
    void playTurn(Game& game, int pid);

    // What the AI remembers during one player's turn.
    struct TurnPlan {
        const Game* game = nullptr;
        int pid = -1;
        int turn = -1;
        std::set<int> cityTargets;  // neutral cities a unit is already heading for
        bool bought = false;        // purchases done this turn (new units then get to act)
    };

private:
    TurnPlan plan_;
};

}  // namespace im
