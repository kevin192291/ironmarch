#pragma once
// Kinds of ground, and how each kind of movement copes with them.

#include <cstdint>

namespace im {

inline constexpr int kImpassable = 99;  // a move cost no unit can pay

enum class Terrain : uint8_t { Water, Plains, Forest, Hills, Mountains, Desert, Count };

// How a unit gets around: on foot, on wheels or on tracks.
enum MoveClass : uint8_t { MC_Foot, MC_Wheels, MC_Tracks, MC_Count };

struct TerrainInfo {
    const char* name;
    int defensePct;          // extra defence for a unit standing here
    int moveCost[MC_Count];  // kImpassable = cannot enter
};

const TerrainInfo& terrainInfo(Terrain t);
const char* moveClassName(MoveClass mc);

}  // namespace im
