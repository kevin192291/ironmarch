#include "actors/units/types/Infantry.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Infantry::stats() const {
    static constexpr UnitStats kStats{
        .name = "Infantry",
        .description = "Cheap foot soldiers. Good for claiming cities and holding them.",
        .cost = 10,
        .moves = 6,
        .moveClass = MC_Foot,
        .attack = 3,
        .defense = 3,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 0,
        .prerequisite = -1,
        .researchColumn = 0,
        .researchRow = 0,
        .tileSetPicture = 217,
    };
    return kStats;
}

void Infantry::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 8.f);
    sprite::soldier(canvas, 14, false);
    canvas.rect(10, 15, 3, 2, kBrown);   // stock
    canvas.rect(12, 14, 15, 2, kDark);   // rifle
    canvas.rect(25, 13, 1, 1, kDark);
    canvas.rect(14, 16, 3, 2, kSkin);    // hand
}

}  // namespace im
