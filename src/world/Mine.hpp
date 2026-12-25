#pragma once
// Mines: gold mines, coal mines and wood mills on the map. A Bulldozer opens one; from then on it
// makes credits every turn, and they pile up there until a Truck is stationed on it to haul them
// away. Mines belong to nobody: whoever's Truck stands on one gets the
// money, and can add a factory to it to make it yield more.

#include "core/Geometry.hpp"

#include <cstdint>

namespace im {

enum class MineKind : uint8_t { Gold, Coal, Wood, Count };

struct MineInfo {
    const char* name;  // "Gold mine"
    int yield;         // credits a turn
};
const MineInfo& mineInfo(MineKind k);

inline constexpr int kMineStockTurns = 10;  // how many turns' credits pile up while no Truck comes

inline constexpr int kMineFactoryCost = 50;
inline constexpr int kMineFactoryPct = 20;  // how much more a mine with a factory makes

struct Mine {
    P pos;
    MineKind kind = MineKind::Gold;
    bool open = false;
    int stock = 0;  // credits waiting for a Truck
    bool factory = false;

    const char* name() const { return mineInfo(kind).name; }
    int yield() const { return factory ? yieldWithFactory() : mineInfo(kind).yield; }  // credits a turn
    int yieldWithFactory() const { return (mineInfo(kind).yield * (100 + kMineFactoryPct) + 50) / 100; }  // to the nearest credit
};

}  // namespace im
