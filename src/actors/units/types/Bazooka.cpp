#include "actors/units/types/Bazooka.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Bazooka::stats() const {
    static constexpr UnitStats kStats{
        .name = "Bazooka",
        .description = "Anti-tank soldiers: +60% attack against vehicles. Slow.",
        .cost = 25,
        .moves = 4,
        .moveClass = MC_Foot,
        .attack = 5,
        .defense = 3,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 12,
        .prerequisite = -1,
        .researchColumn = 1,
        .researchRow = 0,
        .tileSetPicture = 247,
    };
    return kStats;
}

double Bazooka::attackAgainst(const IUnit& defender) const {
    return attack() * (defender.isVehicle() ? kAntiArmorPct / 100.0 : 1.0);
}

void Bazooka::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 8.f);
    sprite::soldier(canvas, 13, true);
    canvas.thick(5.f, 11.f, 25.f, 9.f, 2.1f, kMetalDark);
    canvas.line(6, 10, 24, 8, kMetal);
    canvas.rect(24, 6, 4, 6, kDark);
    canvas.circle(5.f, 11.f, 2.2f, kBlack);
    canvas.rect(14, 12, 2, 3, kSkin);
}

}  // namespace im
