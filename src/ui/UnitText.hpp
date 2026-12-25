#pragma once
// Units in words, for panels, windows and tooltips.

#include <string>

namespace im {

class Game;
class Unit;

std::string attackText(const Unit& kind);  // "7", "10 vs air" or "none"
std::string unitLine(int type);            // "Atk 7  Def 3  Move 6  Range 2-6"
// A unit type's name for n of them: "Artillery" and "Infantry" stay as they are; "Light Tank" becomes "Light Tanks".
std::string plural(int type, int n);
// When player `pid` will have researched `type`: "next turn", "3 turns", "now", or "" without a University.
std::string researchEta(const Game& game, int pid, int type);

}  // namespace im
