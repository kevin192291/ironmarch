#pragma once
// What an attack would do, worked out before anyone fires.

namespace im {

struct AttackPreview {
    int dmg = 0;
    int counter = 0;
    bool kills = false;
    bool dies = false;
};

// What a group attack did (or would do).
struct VolleyResult {
    int squad = 0;      // units that could take part
    int shots = 0;      // attacks made
    int dmg = 0;        // damage dealt in all
    int destroyed = 0;  // enemy units destroyed
    int left = 0;       // enemy units still on the target tile
    int hpLeft = 0;     // HP of the strongest enemy left there
    int taken = 0;      // damage your units took from counter-attacks
    int lost = 0;       // your units destroyed by counter-attacks
};

}  // namespace im
