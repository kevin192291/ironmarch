#include "actors/units/types/Warthog.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Warthog::stats() const {
    static constexpr UnitStats kStats{
        .name = "Warthog",
        .description = "Armoured ground-attack jet with a huge cannon. Slow, but hits like a Heavy Tank and is hard to shoot down.",
        .cost = 110,
        .moves = 6,
        .moveClass = MC_Air,
        .attack = 13,
        .defense = 10,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 55,
        .prerequisite = U_Helicopter,
        .researchColumn = 1,
        .researchRow = 4,
        .tileSetPicture = 241,
    };
    return kStats;
}

void Warthog::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.rect(2, 7, 2, 9, kTeamDark);  // tail
    canvas.rect(2, 13, 6, 2, kTeamDark);
    canvas.rect(4, 13, 21, 6, kTeam);
    canvas.rect(4, 13, 21, 1, kTeamLight);
    canvas.rect(4, 18, 21, 1, kTeamDark);
    canvas.ellipse(26.f, 16.f, 3.5f, 3.f, kTeam);
    canvas.rect(28, 17, 4, 2, kBlack);  // cannon
    canvas.ellipse(23.f, 12.f, 3.2f, 2.4f, kGlass);
    canvas.ellipse(10.f, 10.f, 5.f, 2.8f, kMetalDark);  // engine pod
    canvas.rect(14, 8, 2, 5, kMetalLight);
    canvas.rect(9, 18, 12, 3, kTeamDark);  // straight wing
    canvas.rect(10, 21, 2, 3, kDark);      // bombs
    canvas.rect(14, 21, 2, 3, kDark);
    canvas.rect(18, 21, 2, 3, kDark);
}

}  // namespace im
