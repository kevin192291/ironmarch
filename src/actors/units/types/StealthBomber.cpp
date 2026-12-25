#include "actors/units/types/StealthBomber.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& StealthBomber::stats() const {
    static constexpr UnitStats kStats{
        .name = "Stealth Bomber",
        .description = "Heavy bomber that enemies cannot see or shoot at, unless it is near one of their cities with a Radar.",
        .cost = 160,
        .moves = 11,
        .moveClass = MC_Air,
        .attack = 14,
        .defense = 4,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 80,
        .prerequisite = U_StrikeJet,
        .researchColumn = 3,
        .researchRow = 3,
        .tileSetPicture = 245,
    };
    return kStats;
}

void StealthBomber::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.tri(16, 5, 0.5f, 19, 16, 17, kDark);  // the flying wing, seen from above
    canvas.tri(16, 5, 31.5f, 19, 16, 17, kBlack);
    canvas.tri(3, 18, 10, 14, 9, 21, kDark);
    canvas.tri(29, 18, 22, 14, 23, 21, kBlack);
    canvas.tri(16, 7, 10, 18, 22, 18, kTeamDark);
    canvas.tri(16, 9, 12, 17, 20, 17, kTeam);
    canvas.rect(15, 9, 2, 2, kGlass);
    canvas.line(16, 5, 1, 18, kMetalDark);
    canvas.line(16, 5, 30, 18, kMetalDark);
}

}  // namespace im
