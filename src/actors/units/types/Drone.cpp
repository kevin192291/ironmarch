#include "actors/units/types/Drone.hpp"

#include "art/Palette.hpp"
#include "art/UnitSprites.hpp"

namespace im {

using namespace palette;

const UnitStats& Drone::stats() const {
    static constexpr UnitStats kStats{
        .name = "Drone",
        .description = "Cheap little aircraft. Weak and fragile, but only an AA Tank can hit it.",
        .cost = 18,
        .moves = 7,
        .moveClass = MC_Air,
        .attack = 2,
        .defense = 1,
        .minRange = 1,
        .maxRange = 1,
        .researchCost = 12,
        .prerequisite = -1,
        .researchColumn = 0,
        .researchRow = 3,
    };
    return kStats;
}

void Drone::paint(Canvas& canvas) const {
    sprite::shadow(canvas, 6.f);
    canvas.line(9, 11, 23, 17, kMetalDark);  // rotor arms
    canvas.line(23, 11, 9, 17, kMetalDark);
    canvas.rect(12, 12, 8, 5, kTeam);
    canvas.rect(12, 12, 8, 1, kTeamLight);
    canvas.rect(12, 16, 8, 1, kTeamDark);
    canvas.ellipse(8.f, 10.f, 5.f, 1.3f, kMetalLight);
    canvas.ellipse(24.f, 10.f, 5.f, 1.3f, kMetalLight);
    canvas.ellipse(8.f, 17.5f, 5.f, 1.3f, kMetal);
    canvas.ellipse(24.f, 17.5f, 5.f, 1.3f, kMetal);
    canvas.circle(16.f, 18.5f, 1.6f, kBlack);  // camera
    canvas.set(16, 18, kRed);
}

}  // namespace im
