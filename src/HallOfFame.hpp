#pragma once

#include <string>
#include <vector>

namespace im {

struct HofEntry {
    int score = 0;
    std::string name;
    std::string empire;
    std::string outcome;
    int turn = 0;
    std::string date;
    std::string details;  // difficulty, map size, opponents
};

std::vector<HofEntry> loadHallOfFame();
// Inserts the entry and keeps the best 20. Returns its rank (1-based) or 0 if it did not make the list.
int addToHallOfFame(const HofEntry& e);

}  // namespace im
