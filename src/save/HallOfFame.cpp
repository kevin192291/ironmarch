#include "save/HallOfFame.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "save/Paths.hpp"

namespace im {

namespace {

std::string hofPath() { return dataDir() + "/halloffame.tsv"; }

std::string clean(std::string s) {
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    return s;
}

}  // namespace

std::vector<HofEntry> loadHallOfFame() {
    std::vector<HofEntry> out;
    std::ifstream f(hofPath());
    std::string line;
    while (std::getline(f, line)) {
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string col;
        while (std::getline(ss, col, '\t')) cols.push_back(col);
        if (cols.size() < 7) continue;
        HofEntry e;
        try {
            e.score = std::stoi(cols[0]);
            e.turn = std::stoi(cols[4]);
        } catch (...) {
            continue;
        }
        e.name = cols[1];
        e.empire = cols[2];
        e.outcome = cols[3];
        e.date = cols[5];
        e.details = cols[6];
        out.push_back(e);
    }
    std::stable_sort(out.begin(), out.end(), [](const HofEntry& a, const HofEntry& b) { return a.score > b.score; });
    return out;
}

int addToHallOfFame(const HofEntry& e) {
    std::vector<HofEntry> all = loadHallOfFame();
    all.push_back(e);
    std::stable_sort(all.begin(), all.end(), [](const HofEntry& a, const HofEntry& b) { return a.score > b.score; });
    int rank = 0;
    for (size_t i = 0; i < all.size() && i < 20; ++i)
        if (all[i].score == e.score && all[i].name == e.name && all[i].date == e.date &&
            all[i].turn == e.turn) {
            rank = static_cast<int>(i) + 1;
            break;
        }
    if (all.size() > 20) all.resize(20);
    std::ofstream f(hofPath(), std::ios::trunc);
    for (const HofEntry& h : all)
        f << h.score << '\t' << clean(h.name) << '\t' << clean(h.empire) << '\t' << clean(h.outcome) << '\t' << h.turn << '\t'
          << clean(h.date) << '\t' << clean(h.details) << '\n';
    return rank;
}

}  // namespace im
