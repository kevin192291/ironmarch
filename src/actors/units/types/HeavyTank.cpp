#include "actors/units/types/HeavyTank.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& HeavyTank::stats() const {
    static constexpr UnitStats kStats{
        .name = "Heavy Tank",
        .description = "The strongest unit in the field. Slow and expensive.",
        .cost = 110,
        .moves = 8,
        .moveClass = MC_Tracks,
        .attack = 12,
        .defense = 11,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 65,
        .prerequisite = U_BattleTank,
        .researchColumn = 3,
        .researchRow = 1,
        .tileSetPicture = 218,
    };
    return kStats;
}

void HeavyTank::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 14.f);
    sprite::tracks(canvas, 3, 28, 21);
    canvas.rect(3, 19, 25, 2, kTeamDark);  // side skirt
    sprite::hull(canvas, 3, 26, 13, 7);
    canvas.rect(7, 7, 14, 6, kTeam);
    canvas.rect(7, 7, 14, 1, kTeamLight);
    canvas.rect(7, 12, 14, 1, kTeamDark);
    canvas.rect(20, 8, 9, 3, kMetalDark);
    canvas.rect(20, 8, 9, 1, kMetal);
    canvas.rect(28, 7, 3, 5, kDark);
    canvas.rect(10, 5, 5, 2, kDark);
    canvas.set(16, 9, kTeamLight);
    canvas.set(18, 9, kTeamLight);
}

}  // namespace im
