#include "ui/animations/MoveAnimation.hpp"

#include <algorithm>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/animations/AnimationPlayer.hpp"

namespace im {

using namespace screen;

MoveAnimation::MoveAnimation(GameScreen& screen, const GameEvent& event)
    : Animation(screen, event, 0.08f * static_cast<float>(event.path.size() - 1)), path_(event.path) {}

void MoveAnimation::begin() {
    const int dx = path_.back().x - path_.front().x;
    if (dx != 0) screen_.animations().turn(unit_, dx < 0);
    playMoveSound();
}

std::string MoveAnimation::caption() const { return screen_.animations().unitLabel(unit_) + " moves."; }

float MoveAnimation::stepsDone() const { return std::clamp(t / duration_, 0.f, 1.f) * static_cast<float>(path_.size() - 1); }

void MoveAnimation::drawBelowUnits(MapCanvas& canvas, Batch& batch) const {
    const sf::Color team = teamColor();
    const float done = stepsDone();
    for (size_t i = 0; i + 1 < path_.size(); ++i) {
        const float part = std::clamp(done - static_cast<float>(i), 0.f, 1.f);
        if (part <= 0.f) break;
        const sf::Vector2f a = tileCenter(path_[i]);
        const sf::Vector2f b = a + (tileCenter(path_[i + 1]) - a) * part;
        canvas.line(batch, a, b, 5.f, sf::Color(0, 0, 0, 160));
        canvas.line(batch, a, b, 3.f, sf::Color(team.r, team.g, team.b, 220));
    }
    canvas.fill(batch, {tileCenter(path_[0]) - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(team.r, team.g, team.b, 200));
}

void MoveAnimation::drawFrames(MapCanvas& canvas, Batch& batch) const { canvas.frameTile(batch, path_.back(), blinkingTeamColor(), 2.f); }

bool MoveAnimation::carries(int unit, sf::Vector2f& pos, P& tile) const {
    if (unit != unit_) return false;
    pos = at(path_.front());
    tile = path_.front();
    if (started) {
        const float done = stepsDone();
        const size_t i = std::min(static_cast<size_t>(done), path_.size() - 2);
        pos = at(path_[i]) + (at(path_[i + 1]) - at(path_[i])) * (done - static_cast<float>(i));
    }
    return true;
}

}  // namespace im
