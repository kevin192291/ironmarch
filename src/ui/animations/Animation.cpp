#include "ui/animations/Animation.hpp"

#include <cmath>

#include "ui/GameScreen.hpp"

namespace im {

Animation::Animation(GameScreen& screen, const GameEvent& event, float duration)
    : ScreenPart(screen), player_(event.player), unit_(event.unit), from_(event.from), to_(event.to), duration_(duration) {}

sf::Color Animation::teamColor() const { return kPlayerColors[game().player(player_).color]; }

float Animation::blink() const { return 0.6f + 0.4f * std::sin(time() * 14.f); }

sf::Color Animation::blinkingTeamColor() const {
    sf::Color c = teamColor();
    c.a = static_cast<uint8_t>(255 * blink());
    return c;
}

std::string Animation::empire() const { return player_ >= 0 ? game().player(player_).empire : ""; }

void Animation::playMoveSound() const { snd_.play(Sfx::Move, isMine() ? 35.f : 22.f); }

}  // namespace im
