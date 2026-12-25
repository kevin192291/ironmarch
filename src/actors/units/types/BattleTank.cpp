#include "actors/units/types/BattleTank.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& BattleTank::stats() const {
    static constexpr UnitStats kStats{
        .name = "Battle Tank",
        .description = "Heavy armour and a big gun.",
        .cost = 75,
        .moves = 10,
        .moveClass = MC_Tracks,
        .attack = 9,
        .defense = 8,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 40,
        .prerequisite = U_LightTank,
        .researchColumn = 2,
        .researchRow = 1,
        .tileSetPicture = 211,
    };
    return kStats;
}

void BattleTank::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    sprite::tracks(canvas, 4, 27, 21);
    sprite::hull(canvas, 4, 25, 15, 6);
    canvas.rect(9, 10, 11, 5, kTeam);
    canvas.rect(9, 10, 11, 1, kTeamLight);
    canvas.rect(10, 9, 4, 1, kTeamDark);
    canvas.rect(19, 11, 11, 2, kMetalDark);
    canvas.rect(29, 10, 2, 4, kDark);
    canvas.rect(12, 8, 2, 2, kDark);
}

}  // namespace im
