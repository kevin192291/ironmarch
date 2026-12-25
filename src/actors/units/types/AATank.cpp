#include "actors/units/types/AATank.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& AATank::stats() const {
    static constexpr UnitStats kStats{
        .name = "AA Tank",
        .description = "The only unit that can hit aircraft, up to 3 tiles away, even after moving. Cannot attack ground units.",
        .cost = 45,
        .moves = 10,
        .moveClass = MC_Tracks,
        .attack = 10,
        .defense = 4,
        .minRange = 1,
        .maxRange = 3,
        .researchCost = 16,
        .prerequisite = -1,
        .researchColumn = 2,
        .researchRow = 0,
        .tileSetPicture = 215,
    };
    return kStats;
}

bool AATank::canHit(P from, P target) const { return distSq(from, target) <= maxRange() * maxRange() + maxRange(); }

void AATank::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    sprite::tracks(canvas, 4, 27, 21);
    sprite::hull(canvas, 4, 24, 16, 5);
    canvas.rect(9, 10, 10, 6, kTeam);
    canvas.rect(9, 10, 10, 1, kTeamLight);
    canvas.rect(9, 15, 10, 1, kTeamDark);
    canvas.thick(16.f, 12.f, 25.f, 2.f, 0.9f, kMetalDark);  // twin barrels, pointing at the sky
    canvas.thick(19.f, 13.f, 28.f, 3.f, 0.9f, kMetalDark);
    canvas.line(6, 5, 6, 10, kDark);                        // radar dish
    canvas.ellipse(6.f, 5.f, 3.5f, 2.f, kMetalLight);
    canvas.rect(6, 10, 4, 2, kDark);
}

}  // namespace im
