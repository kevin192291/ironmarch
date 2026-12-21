#include "Rules.hpp"

namespace im {

namespace {

constexpr int X = kImpassable;

//                                  name         def%   foot wheels tracks
const TerrainInfo kTerrain[] = {{"Water", 0, {X, X, X}},      {"Plains", 0, {1, 1, 1}},
                                {"Forest", 20, {1, 3, 2}},    {"Hills", 30, {2, 3, 2}},
                                {"Mountains", 50, {3, X, X}}, {"Desert", 0, {1, 2, 1}}};

const UnitInfo kUnits[U_Count] = {
    // name, desc, cost, moves, class, atk, def, minR, maxR, factory, research, prereq, antiArmor
    {"Infantry", "Cheap foot soldiers. Good for claiming cities and holding them.", 10, 3, MC_Foot, 3, 3, 1, 1, false, 0, -1,
     false},
    {"Recon", "Fast armed jeep. Races ahead to claim distant cities.", 20, 6, MC_Wheels, 4, 2, 1, 1, true, 0, -1, false},
    {"Bazooka", "Anti-tank soldiers: +60% attack against vehicles. Slow.", 25, 2, MC_Foot, 5, 3, 1, 1, false, 12, -1, true},
    {"Artillery", "Long-range gun: shells targets 2 to 6 tiles away. Cannot move and fire in the same turn, and cannot strike back.",
     40, 4, MC_Tracks, 7, 2, 2, 6, true, 20, -1, false},
    {"Light Tank", "Fast, sturdy tank. The workhorse of an army.", 45, 6, MC_Tracks, 6, 5, 1, 1, true, 20, -1, false},
    {"Rocket Launcher", "Rockets reach 3 to 8 tiles away. Cannot move and fire in the same turn, and cannot strike back.", 70, 4,
     MC_Wheels, 9, 2, 3, 8, true, 40, U_Artillery, false},
    {"Battle Tank", "Heavy armour and a big gun.", 75, 5, MC_Tracks, 9, 8, 1, 1, true, 40, U_LightTank, false},
    {"Heavy Tank", "The strongest unit in the field. Slow and expensive.", 110, 4, MC_Tracks, 12, 11, 1, 1, true, 65,
     U_BattleTank, false},
};

const BuildingInfo kBuildings[B_Count] = {
    {"Factory", "Lets this city build vehicles: jeeps, artillery and tanks.", 80},
    {"Bank", "+50% tax income from this city, starting now.", 90},
    {"University", "Discovers a new unit type at once (you pick it), then makes research points every turn.", 100},
    {"Bunker", "+40% more defence for the units in this city.", 50},
    {"Hospital", "Units in this city heal 5 HP a turn instead of 2, and get treated at once.", 60},
};

}  // namespace

const TerrainInfo& terrainInfo(Terrain t) { return kTerrain[static_cast<int>(t)]; }
const UnitInfo& unitInfo(int type) { return kUnits[type]; }
const BuildingInfo& buildingInfo(int b) { return kBuildings[b]; }

const char* moveClassName(MoveClass mc) {
    switch (mc) {
        case MC_Foot: return "foot";
        case MC_Wheels: return "wheels";
        default: return "tracks";
    }
}

int cityTax(int size) {
    static const int tax[] = {0, 6, 10, 14, 20};
    return tax[size < 0 ? 0 : (size > 4 ? 4 : size)];
}

int universityResearch(int size) { return 3 + 2 * size; }  // village 5, town 7, city 9, capital 11

const char* citySizeName(int size) {
    switch (size) {
        case 1: return "Village";
        case 2: return "Town";
        case 3: return "City";
        default: return "Capital";
    }
}

}  // namespace im
