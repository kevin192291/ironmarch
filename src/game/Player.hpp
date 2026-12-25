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
    int color = 0;       // picks the empire name and its colour; no two players have the same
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
    bool canResearch(int unitType) const;  // not known yet, and what comes before it is
    void pickResearch();                   // keeps what is being researched, or picks the next if there is nothing
    void learn(int unitType);              // knows it from now on, and has to pick something new to research
    // The first word of the empire's name: "Azure".
    std::string adjective() const;
};

// The empire and the leader that go with a player colour. Every number has names of its own,
// however many empires play.
std::string empireName(int color);
std::string leaderName(int color);

}  // namespace im
