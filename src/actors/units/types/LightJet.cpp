#include "actors/units/types/LightJet.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& LightJet::stats() const {
    static constexpr UnitStats kStats{
        .name = "Light Attack Jet",
        .description = "Light attack jet. Quick, with a modest punch.",
        .cost = 60,
        .moves = 9,
        .moveClass = MC_Air,
        .attack = 7,
        .defense = 4,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 25,
        .prerequisite = U_Drone,
        .researchColumn = 1,
        .researchRow = 3,
        .tileSetPicture = 243,
    };
    return kStats;
}

void LightJet::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 10.f);
    canvas.tri(4, 14, 10, 14, 4, 6, kTeamDark);  // tail fin
    canvas.rect(4, 13, 19, 4, kTeam);
    canvas.rect(4, 13, 19, 1, kTeamLight);
    canvas.tri(23, 13, 23, 17, 30, 16, kTeam);  // nose
    canvas.ellipse(20.f, 12.5f, 3.6f, 2.f, kGlass);
    canvas.tri(9, 16, 19, 16, 7, 22, kTeamDark);  // wing
    canvas.rect(11, 19, 7, 2, kMetalLight);       // missile
    canvas.rect(18, 19, 2, 2, kRed);
    canvas.rect(2, 14, 2, 3, kDark);  // exhaust
}

}  // namespace im
