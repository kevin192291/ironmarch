#include "actors/units/types/RocketLauncher.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& RocketLauncher::stats() const {
    static constexpr UnitStats kStats{
        .name = "Rocket Launcher",
        .description = "Rockets reach 3 to 8 tiles away. Cannot move and fire in the same turn, and cannot strike back.",
        .cost = 70,
        .moves = 8,
        .moveClass = MC_Wheels,
        .attack = 9,
        .defense = 2,
        .minRange = 3,
        .maxRange = 8,
        .researchCost = 40,
        .prerequisite = U_Artillery,
        .researchColumn = 2,
        .researchRow = 2,
        .tileSetPicture = 227,
    };
    return kStats;
}

void RocketLauncher::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 13.f);
    canvas.rect(3, 19, 26, 3, kDark);
    canvas.rect(21, 12, 8, 8, kTeam);
    canvas.rect(21, 12, 8, 1, kTeamLight);
    canvas.rect(24, 13, 4, 3, kGlass);
    canvas.rect(4, 16, 17, 3, kTeamDark);
    canvas.thick(6.f, 14.f, 18.f, 6.f, 3.2f, kTeam);
    canvas.thick(6.f, 14.f, 18.f, 6.f, 2.0f, kMetalDark);
    for (int k = 0; k < 3; ++k) {
        const int y = 8 + k * 2;
        canvas.line(9, y + 3, 19, y - 3, kMetalLight);
        canvas.set(19, y - 3, kRed);
        canvas.set(20, y - 3, kRed);
    }
    sprite::wheel(canvas, 8.f, 23.f, 3.f);
    sprite::wheel(canvas, 15.f, 23.f, 3.f);
    sprite::wheel(canvas, 25.f, 23.f, 3.f);
}

}  // namespace im
