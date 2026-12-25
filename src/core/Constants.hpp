#pragma once
// Numbers the whole game shares.

namespace im {

// There is no limit on how many empires play. The first kPickColors colours are the ones people
// choose from; kPlayerColorCount are drawn in all, and empires beyond that share them (every
// empire still has a name of its own).
inline constexpr int kPickColors = 8;
inline constexpr int kPlayerColorCount = 64;
inline constexpr int kMaxHp = 10;    // full health of every unit
inline constexpr int kNeutral = -1;  // owner of a city nobody holds

inline constexpr int kMaxMapSide = 1500;  // the largest map the game opens; random ones are much smaller (MapGen.hpp)

}  // namespace im
