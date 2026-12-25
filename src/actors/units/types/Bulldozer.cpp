#include "actors/units/types/Bulldozer.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Bulldozer::stats() const {
    static constexpr UnitStats kStats{
        .name = "Bulldozer",
        .description = "Opens gold mines, coal mines and wood mills (B, on the mine or beside it), so that Trucks can work them. Unarmed.",
        .cost = 25,
        .moves = 8,
        .moveClass = MC_Tracks,
        .attack = 0,
        .defense = 2,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 0,
        .prerequisite = -1,
        .researchColumn = 3,
        .researchRow = 2,
        .tileSetPicture = 228,
    };
    return kStats;
}

void Bulldozer::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.rect(5, 13, 17, 7, kTeam);
    canvas.rect(5, 13, 17, 1, kTeamLight);
    canvas.rect(5, 19, 17, 1, kTeamDark);
    canvas.rect(6, 6, 9, 8, kTeam);  // the cab
    canvas.rect(5, 5, 11, 2, kTeamDark);
    canvas.rect(8, 8, 6, 4, kGlass);
    canvas.rect(18, 8, 2, 5, kDark);  // the exhaust
    sprite::tracks(canvas, 3, 23, 19);
    canvas.thick(20.f, 20.f, 27.f, 20.f, 0.8f, kMetalDark);  // the arm and the blade
    canvas.rect(27, 12, 3, 13, kMetal);
    canvas.rect(27, 12, 1, 13, kMetalLight);
    canvas.rect(29, 23, 2, 2, kMetalDark);
}

}  // namespace im
