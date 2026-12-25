#pragma once
// The numbers that describe one kind of unit. Each unit class has one (see its stats()).

#include "world/Terrain.hpp"

namespace im {

struct UnitStats {
    const char* name;         // "Light Tank"
    const char* description;  // one or two sentences for the recruit list
    int cost;                 // credits to recruit one
    int moves;                // movement points per turn (see world/Terrain.cpp for what each tile costs)
    MoveClass moveClass;      // foot, wheels, tracks or air: what the terrain costs it
    int attack;
    int defense;
    int minRange;      // closest tile it can hit (1 = next to it)
    int maxRange;      // farthest tile it can hit (1 = only next to it)
    int researchCost;  // research points to discover it; 0 = known from the start
    int prerequisite;  // the UnitType that must be discovered first, or -1
    // Its place in the Research window. Left out: the window finds it a free one.
    int researchColumn = -1;
    int researchRow = -1;
    int tileSetPicture = -1;  // its picture's number in a tile set (see Art::loadSet), if that has one
};

}  // namespace im
