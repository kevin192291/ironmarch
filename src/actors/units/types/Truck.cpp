#include "actors/units/types/Truck.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Truck::stats() const {
    static constexpr UnitStats kStats{
        .name = "Truck",
        .description = "Brings in the money from a mine: station it on one a Bulldozer has opened. Fast on roads, slow off them. Unarmed.",
        .cost = 20,
        .moves = 12,
        .moveClass = MC_Wheels,
        .attack = 0,
        .defense = 1,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 0,
        .prerequisite = -1,
        .researchColumn = 3,
        .researchRow = 0,
        .tileSetPicture = 229,
    };
    return kStats;
}

void Truck::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.rect(2, 10, 18, 11, kTeam);  // the load bed
    canvas.rect(2, 10, 18, 1, kTeamLight);
    canvas.rect(2, 20, 18, 1, kTeamDark);
    for (int x = 6; x < 20; x += 5) canvas.rect(x, 11, 1, 9, kTeamDark);
    canvas.ellipse(11.f, 10.f, 7.f, 3.f, kBrown);  // heaped with ore
    canvas.rect(8, 8, 2, 1, kMetalLight);
    canvas.rect(13, 9, 2, 1, kMetalLight);
    canvas.rect(21, 12, 8, 9, kTeam);  // the cab
    canvas.rect(21, 12, 8, 1, kTeamLight);
    canvas.rect(24, 14, 4, 3, kGlass);
    canvas.rect(28, 19, 2, 2, kMetalDark);
    sprite::wheel(canvas, 7.f, 22.5f, 3.4f);
    sprite::wheel(canvas, 14.5f, 22.5f, 3.4f);
    sprite::wheel(canvas, 25.f, 22.5f, 3.4f);
}

}  // namespace im
