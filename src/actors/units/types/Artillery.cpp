#include "actors/units/types/Artillery.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Artillery::stats() const {
    static constexpr UnitStats kStats{
        .name = "Artillery",
        .description = "Long-range gun: shells targets 2 to 6 tiles away. Cannot move and fire in the same turn, and cannot strike back.",
        .cost = 40,
        .moves = 8,
        .moveClass = MC_Tracks,
        .attack = 7,
        .defense = 2,
        .minRange = 2,
        .maxRange = 6,
        .researchCost = 20,
        .prerequisite = -1,
        .researchColumn = 1,
        .researchRow = 2,
        .tileSetPicture = 220,
    };
    return kStats;
}

void Artillery::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    sprite::tracks(canvas, 6, 26, 21);
    sprite::hull(canvas, 6, 23, 16, 5);
    canvas.rect(9, 11, 10, 5, kTeam);
    canvas.rect(9, 11, 10, 1, kTeamLight);
    canvas.thick(16.f, 13.f, 29.f, 4.f, 1.6f, kMetalDark);
    canvas.line(17, 12, 28, 4, kMetal);
    canvas.rect(28, 2, 3, 3, kDark);
}

}  // namespace im
