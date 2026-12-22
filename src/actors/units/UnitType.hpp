#pragma once
// Every kind of unit, as a number. The numbers are stored in save files and pick each unit's
// column in the sprite atlas, so new kinds go at the end, before U_Count.

namespace im {

enum UnitType : int {
    U_Infantry,
    U_Recon,
    U_Bazooka,
    U_Artillery,
    U_LightTank,
    U_RocketLauncher,
    U_BattleTank,
    U_HeavyTank,
    U_Count
};

}  // namespace im
