#include "actors/units/types/LightTank.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& LightTank::stats() const {
    static constexpr UnitStats kStats{
        .name = "Light Tank",
        .description = "Fast, sturdy tank. The workhorse of an army.",
        .cost = 45,
        .moves = 12,
        .moveClass = MC_Tracks,
        .attack = 6,
        .defense = 5,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 20,
        .prerequisite = -1,
        .researchColumn = 1,
        .researchRow = 1,
        .tileSetPicture = 212,
    };
    return kStats;
}

void LightTank::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 12.f);
    sprite::tracks(canvas, 6, 25, 21);
    sprite::hull(canvas, 6, 23, 16, 5);
    canvas.ellipse(14.f, 14.f, 5.5f, 3.2f, kTeam);
    canvas.ellipse(12.5f, 13.f, 2.6f, 1.3f, kTeamLight);
    canvas.rect(19, 13, 8, 2, kMetalDark);
    canvas.rect(26, 12, 2, 4, kDark);
}

}  // namespace im
