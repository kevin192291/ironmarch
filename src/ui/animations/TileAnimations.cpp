#include "ui/animations/TileAnimations.hpp"

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/animations/AnimationPlayer.hpp"

namespace im {

using namespace screen;

void DestroyedAnimation::begin() {
    screen_.animations().dropGhost(seq);
    screen_.animations().addExplosion(tileCenter(to_), true);
    snd_.play(Sfx::Explode, 60.f);
}

std::string DestroyedAnimation::caption() const { return screen_.animations().unitLabel(unit_) + " is destroyed!"; }

void TileAnimation::drawFrames(MapCanvas& canvas, Batch& batch) const { canvas.frameTile(batch, to_, blinkingTeamColor(), 2.f); }

void ClaimAnimation::begin() {
    end();
    const City* c = game().city(city_);
    screen_.animations().addFloater(tileCenter(to_) - sf::Vector2f{0.f, 10.f},
                                    (before_ == kNeutral ? "Claimed! +" : "Captured! +") + std::to_string(c ? c->tax() : 0), teamColor());
    snd_.play(Sfx::Found, isMine() ? 60.f : 40.f);
}

void ClaimAnimation::end() { screen_.animations().showOwner(city_); }

std::string ClaimAnimation::caption() const {
    const City* c = game().city(city_);
    const std::string cityName = c ? c->name() : "a city";
    if (before_ == kNeutral) return "The " + empire() + " claims " + cityName + ".";
    return "The " + empire() + " captures " + cityName + " from the " + game().player(before_).empire + "!";
}

void RecruitAnimation::begin() {
    screen_.animations().addFloater(tileCenter(to_) - sf::Vector2f{0.f, 8.f}, "New!", sf::Color(255, 255, 200));
    if (isMine()) snd_.play(Sfx::Build, 40.f);
}

std::string RecruitAnimation::caption() const {
    if (unseen) return "";
    const City* c = game().city(city_);
    return "The " + empire() + " recruits " + screen_.animations().unitLabel(unit_) + (c ? " in " + c->name() : "") + ".";
}

}  // namespace im
