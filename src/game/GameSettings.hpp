#pragma once
// What the player chooses before a game.

#include <cstdint>
#include <string>
#include <vector>

namespace im {

enum class Difficulty : uint8_t { Easy, Normal, Hard };

struct GameSettings {
    int mapW = 34;
    int mapH = 22;
    int numPlayers = 4;
    int numHumans = 1;
    bool chooseBases = false;  // people pick where their capital stands (else every base is placed for them)
    Difficulty difficulty = Difficulty::Normal;
    int turnLimit = 100;  // 0 = play until one empire is left
    uint64_t seed = 1;
    std::vector<std::string> humanNames;
    std::vector<int> humanColors;  // -1 = pick any free colour
};

}  // namespace im
