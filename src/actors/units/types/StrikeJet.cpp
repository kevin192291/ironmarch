#include "actors/units/types/StrikeJet.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& StrikeJet::stats() const {
    static constexpr UnitStats kStats{
        .name = "Strike Jet",
        .description = "Fast long-range attack jet. Crosses half the map to strike in one turn.",
        .cost = 95,
        .moves = 14,
        .moveClass = MC_Air,
        .attack = 9,
        .defense = 5,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 40,
        .prerequisite = U_LightJet,
        .researchColumn = 2,
        .researchRow = 3,
        .tileSetPicture = 242,
    };
    return kStats;
}

void StrikeJet::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.tri(3, 13, 10, 13, 1, 4, kTeamDark);  // twin tail fins
    canvas.tri(6, 13, 13, 13, 5, 5, kTeam);
    canvas.rect(3, 12, 21, 5, kTeam);
    canvas.rect(3, 12, 21, 1, kTeamLight);
    canvas.rect(3, 16, 21, 1, kTeamDark);
    canvas.tri(24, 12, 24, 17, 31.5f, 15, kMetalDark);  // radar nose
    canvas.ellipse(21.f, 11.5f, 4.f, 2.2f, kGlass);
    canvas.tri(7, 16, 21, 16, 3, 24, kTeamDark);  // swept wing
    canvas.rect(9, 20, 10, 2, kMetalLight);
    canvas.rect(19, 20, 2, 2, kRed);
    canvas.rect(0, 13, 3, 3, {255, 160, 50});  // afterburner
}

}  // namespace im
