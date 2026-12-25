#include "actors/units/types/Galaxy.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Galaxy::stats() const {
    static constexpr UnitStats kStats{
        .name = "C-5 Galaxy",
        .description = "Giant transport plane: carries up to 5 ground units over any terrain. Unarmed. If it is shot down, everyone aboard is lost.",
        .cost = 70,
        .moves = 10,
        .moveClass = MC_Air,
        .attack = 0,
        .defense = 6,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 25,
        .prerequisite = -1,
        .researchColumn = 2,
        .researchRow = 4,
    };
    return kStats;
}

void Galaxy::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 14.f);
    canvas.tri(1, 13, 8, 13, 1, 3, kTeamDark);  // tall T-tail
    canvas.rect(0, 3, 7, 2, kTeam);
    canvas.rect(3, 11, 23, 9, kTeam);
    canvas.ellipse(26.f, 15.5f, 5.f, 4.5f, kTeam);
    canvas.rect(4, 11, 22, 1, kTeamLight);
    canvas.rect(4, 19, 22, 1, kTeamDark);
    canvas.rect(26, 12, 4, 2, kGlass);
    for (int x = 8; x < 24; x += 3) canvas.set(x, 14, kBlack);
    canvas.tri(9, 13, 20, 13, 6, 18, kTeamDark);  // wing
    canvas.ellipse(11.f, 19.5f, 3.f, 1.8f, kMetalDark);  // engines
    canvas.ellipse(18.f, 19.5f, 3.f, 1.8f, kMetalDark);
    canvas.rect(13, 19, 1, 1, kMetalLight);
    canvas.rect(20, 19, 1, 1, kMetalLight);
    canvas.rect(9, 22, 3, 2, kBlack);  // wheels
    canvas.rect(22, 21, 3, 2, kBlack);
}

}  // namespace im
