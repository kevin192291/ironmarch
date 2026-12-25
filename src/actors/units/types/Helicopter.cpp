#include "actors/units/types/Helicopter.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Helicopter::stats() const {
    static constexpr UnitStats kStats{
        .name = "Helicopter",
        .description = "Attack helicopter. Solid all-round aircraft at a fair price.",
        .cost = 45,
        .moves = 6,
        .moveClass = MC_Air,
        .attack = 6,
        .defense = 4,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 22,
        .prerequisite = -1,
        .researchColumn = 0,
        .researchRow = 4,
        .tileSetPicture = 240,
    };
    return kStats;
}

void Helicopter::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 10.f);
    canvas.thick(6.f, 12.f, 15.f, 14.f, 1.4f, kTeamDark);  // tail boom
    canvas.rect(3, 8, 3, 6, kTeam);
    canvas.circle(3.5f, 10.f, 2.4f, kMetalLight);  // tail rotor
    canvas.ellipse(19.f, 15.f, 7.f, 4.6f, kTeam);
    canvas.rect(14, 11, 9, 1, kTeamLight);
    canvas.ellipse(23.f, 14.f, 2.8f, 2.6f, kGlass);
    canvas.rect(18, 7, 2, 4, kDark);  // mast
    canvas.rect(6, 6, 25, 1, kMetalDark);
    canvas.rect(8, 7, 21, 1, kMetal);
    canvas.rect(15, 18, 8, 2, kDark);  // rockets
    canvas.rect(23, 18, 2, 2, kRed);
    canvas.rect(12, 22, 14, 1, kMetalDark);  // skids
    canvas.rect(15, 20, 1, 2, kMetalDark);
    canvas.rect(22, 20, 1, 2, kMetalDark);
}

}  // namespace im
