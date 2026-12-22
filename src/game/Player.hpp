#pragma once
// Player: one empire in the game, human or computer: its treasury, research and record.

#include <array>
#include <string>

#include "actors/units/UnitType.hpp"

namespace im {

struct Player {
    int id = 0;
    std::string name;    // the leader: "Chancellor Varn", or the name a human typed
    std::string empire;  // "Azure Concord"
    int color = 0;       // index into the player colours (also picks the empire name)
    bool human = false;
    bool alive = true;
    int money = 0;
    int research = -1;  // unit type being researched, or -1
    int rp = 0;         // research points stored
    std::array<bool, U_Count> unlocked{};
    int kills = 0;
    int losses = 0;
    int claimed = 0;
    int eliminatedTurn = -1;
    int aiDoneTurn = -1;    // turn on which the AI finished its purchases
    int breakthroughs = 0;  // Universities bought since this player's last turn: each finishes a unit next turn

    bool knows(int unitType) const { return unlocked[static_cast<size_t>(unitType)]; }
    bool canAfford(int cost) const { return money >= cost; }
    // The first word of the empire's name: "Azure".
    std::string adjective() const;
};

// The empire name that goes with a player colour.
const char* empireName(int color);

}  // namespace im
