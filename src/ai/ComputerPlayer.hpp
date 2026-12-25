#pragma once
// ComputerPlayer: the AI. It plays a computer empire's turn one step at a time: each step moves
// or attacks with one unit, and when every unit is finished it does the city purchases. One
// object can play every computer empire in a game; it remembers its plan for the turn in
// progress (which neutral cities its units are already heading for, whether it has shopped).

#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "ai/CityGraph.hpp"
#include "game/Game.hpp"

namespace im {

// Movement costs worked out outwards from one tile, as far as needed. The memory is kept from
// search to search, so a small search costs little on any size of map.
class TileSearch {
public:
    static constexpr int kFar = 1 << 28;  // not reached

    void begin(int tiles);
    int at(int tile) const { return stamp_[static_cast<size_t>(tile)] == now_ ? dist_[static_cast<size_t>(tile)] : kFar; }
    void set(int tile, int d) {
        stamp_[static_cast<size_t>(tile)] = now_;
        dist_[static_cast<size_t>(tile)] = d;
    }

private:
    std::vector<int> dist_;
    std::vector<uint32_t> stamp_;
    uint32_t now_ = 0;
};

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
        std::set<int> mineTargets;  // mines a Truck or Bulldozer is already heading for
        bool bought = false;        // purchases done this turn (new units then get to act)
        int enemyAir = 0;           // enemy aircraft in sight near its cities when the turn began
        int freeCities = 0;         // neutral cities next to its own
    };
    // What the AI works with: its plan, and memory it uses again and again.
    struct Tools {
        TurnPlan plan;
        std::unique_ptr<CityGraph> graph;
        TileSearch from, to, journey;
    };

private:
    Tools tools_;
};

}  // namespace im
