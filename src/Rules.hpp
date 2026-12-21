#pragma once
// All the game's numbers: terrain, units, buildings, cities.

#include <cstdint>

namespace im {

inline constexpr int kMaxPlayers = 8;
inline constexpr int kMaxHp = 10;
inline constexpr int kNeutral = -1;
inline constexpr int kImpassable = 99;

enum class Terrain : uint8_t { Water, Plains, Forest, Hills, Mountains, Desert, Count };

enum MoveClass : uint8_t { MC_Foot, MC_Wheels, MC_Tracks, MC_Count };

enum UnitType : int {
    U_Infantry,
    U_Recon,
    U_Bazooka,
    U_Artillery,
    U_LightTank,
    U_Rockets,
    U_BattleTank,
    U_HeavyTank,
    U_Count
};

enum BuildingType : int { B_Factory, B_Bank, B_University, B_Bunker, B_Hospital, B_Count };

struct TerrainInfo {
    const char* name;
    int defensePct;
    int moveCost[MC_Count];  // kImpassable = cannot enter
};

struct UnitInfo {
    const char* name;
    const char* desc;
    int cost;
    int moves;
    MoveClass mc;
    int attack;
    int defense;
    int minRange;  // 1 = attacks adjacent tiles
    int maxRange;
    bool needsFactory;
    int researchCost;  // 0 = available from the start
    int prereq;        // unit type that must be researched first, or -1
    bool antiArmor;    // +60% attack against vehicles
};

struct BuildingInfo {
    const char* name;
    const char* desc;
    int cost;
};

const TerrainInfo& terrainInfo(Terrain t);
const UnitInfo& unitInfo(int type);
const BuildingInfo& buildingInfo(int b);
const char* moveClassName(MoveClass mc);

inline bool isVehicle(int type) { return unitInfo(type).mc != MC_Foot; }
inline bool isRanged(int type) { return unitInfo(type).maxRange > 1; }

inline constexpr int kCityDefensePct = 40;
inline constexpr int kBunkerDefensePct = 40;
inline constexpr int kCityHeal = 2;
inline constexpr int kHospitalHeal = 5;
inline constexpr int kAntiArmorPct = 160;

int cityTax(int size);             // credits per turn before a Bank
int universityResearch(int size);  // research points per turn from a University
const char* citySizeName(int size);

}  // namespace im
