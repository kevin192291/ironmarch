#include "world/Terrain.hpp"

namespace im {

namespace {

constexpr int X = kImpassable;

//                                  name         def%   foot wheels tracks
const TerrainInfo kTerrain[] = {{"Water", 0, {X, X, X}},      {"Plains", 0, {1, 1, 1}},
                                {"Forest", 20, {1, 3, 2}},    {"Hills", 30, {2, 3, 2}},
                                {"Mountains", 50, {3, X, X}}, {"Desert", 0, {1, 2, 1}}};

}  // namespace

const TerrainInfo& terrainInfo(Terrain t) { return kTerrain[static_cast<int>(t)]; }

const char* moveClassName(MoveClass mc) {
    switch (mc) {
        case MC_Foot: return "foot";
        case MC_Wheels: return "wheels";
        default: return "tracks";
    }
}

}  // namespace im
