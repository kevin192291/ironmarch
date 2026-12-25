#pragma once
// Kinds of ground, and how each kind of movement copes with them. A road tile costs every ground
// unit 1 point, the least there is; open ground costs 2 or more.

#include <cstdint>

namespace im {

inline constexpr int kImpassable = 99;  // a move cost no unit can pay

// (Saved as letters by their number: new ones go at the end.)
enum class Terrain : uint8_t { Water, Plains, Forest, Hills, Mountains, Desert, Swamp, Snow, Count };

// How a unit gets around: on foot, on wheels, on tracks or through the air.
enum MoveClass : uint8_t { MC_Foot, MC_Wheels, MC_Tracks, MC_Air, MC_Count };

struct TerrainInfo {
    const char* name;
    int defensePct;          // extra defence for a unit standing here
    int moveCost[MC_Count];  // kImpassable = cannot enter
};

const TerrainInfo& terrainInfo(Terrain t);
const char* moveClassName(MoveClass mc);

}  // namespace im
