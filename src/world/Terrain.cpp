#include "world/Terrain.hpp"

namespace im {

namespace {

constexpr int X = kImpassable;

//                     name  def%   foot wheels tracks air
const TerrainInfo kTerrain[] = {{"Water", 0, {X, X, X, 1}},
                                {"Plains", 0, {2, 2, 2, 1}},
                                {"Forest", 20, {3, 6, 4, 1}},
                                {"Hills", 30, {4, 6, 4, 1}},
                                {"Mountains", 50, {6, X, X, 1}},
                                {"Sand", 0, {3, 4, 3, 1}},
                                {"Swamp", 10, {4, 8, 6, 1}},
                                {"Snow", 0, {3, 4, 3, 1}}};

}  // namespace

const TerrainInfo& terrainInfo(Terrain t) { return kTerrain[static_cast<int>(t)]; }

const char* moveClassName(MoveClass mc) {
    switch (mc) {
        case MC_Foot: return "foot";
        case MC_Wheels: return "wheels";
        case MC_Air: return "air";
        default: return "tracks";
    }
}

}  // namespace im
