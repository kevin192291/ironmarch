#include "actors/units/types/Recon.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Recon::stats() const {
    static constexpr UnitStats kStats{
        .name = "Recon",
        .description = "Fast armed jeep. Races ahead to claim distant cities.",
        .cost = 20,
        .moves = 12,
        .moveClass = MC_Wheels,
        .attack = 4,
        .defense = 2,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 0,
        .prerequisite = -1,
        .researchColumn = 0,
        .researchRow = 1,
        .tileSetPicture = 210,
    };
    return kStats;
}

void Recon::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.rect(3, 15, 26, 6, kTeam);
    canvas.rect(3, 15, 26, 1, kTeamLight);
    canvas.rect(3, 20, 26, 1, kTeamDark);
    canvas.rect(21, 12, 8, 4, kTeam);
    canvas.rect(21, 12, 8, 1, kTeamLight);
    canvas.thick(18.f, 8.f, 20.f, 13.f, 0.8f, kGlass);
    canvas.circle(13.f, 11.f, 2.6f, kSkin);
    canvas.ellipse(13.f, 9.4f, 3.f, 1.8f, kTeamDark);
    canvas.rect(5, 9, 2, 6, kDark);       // gun post
    canvas.rect(3, 8, 9, 2, kDark);       // machine gun
    canvas.rect(11, 8, 2, 1, kBlack);
    sprite::wheel(canvas, 8.5f, 22.5f, 3.8f);
    sprite::wheel(canvas, 23.5f, 22.5f, 3.8f);
}

}  // namespace im
