#include "ui/animations/AttackAnimation.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/animations/AnimationPlayer.hpp"

namespace im {

using namespace screen;

namespace {

// A shell flies the distance first: longer shots take a little longer.
float flightTime(const GameEvent& e, bool ranged) {
    if (!ranged) return 0.16f;
    return 0.14f + 0.05f * std::hypot(static_cast<float>(e.to.x - e.from.x), static_cast<float>(e.to.y - e.from.y));
}

}  // namespace

AttackAnimation::AttackAnimation(GameScreen& screen, const GameEvent& event, bool ranged)
    : Animation(screen, event, flightTime(event, ranged) + 0.34f),
      target_(event.other),
      damage_(event.a),
      counter_(event.b),
      attackerHp_(event.hpA),
      targetHp_(event.hpB),
      ranged_(ranged),
      hitAt_(flightTime(event, ranged)) {}

void AttackAnimation::begin() {
    if (to_.x != from_.x) {
        screen_.animations().turn(unit_, to_.x < from_.x);
        if (!unseen) screen_.animations().turn(target_, from_.x < to_.x);
    }
    if (ranged_) snd_.play(Sfx::Shot, focus ? 30.f : 12.f);  // the gun fires
}

std::string AttackAnimation::caption() const {
    const AnimationPlayer& names = screen_.animations();
    return names.unitLabel(unit_) + " attacks " + names.unitLabel(target_) + ": -" + std::to_string(damage_) + " HP" +
           (counter_ > 0 ? ", it strikes back: -" + std::to_string(counter_) + " HP." : ".");
}

void AttackAnimation::land(P where, int damage, sf::Color c, float volume) const {
    screen_.animations().addFloater(tileCenter(where), "-" + std::to_string(damage), c);
    screen_.animations().addExplosion(tileCenter(where), false);
    snd_.play(Sfx::Shot, volume);
}

void AttackAnimation::advance() {
    if (!hit_ && t >= hitAt_) {
        hit_ = true;
        screen_.animations().showHp(target_, std::max(0, targetHp_ - damage_));
        land(to_, damage_, sf::Color(255, 80, 60), 55.f);
    }
    if (!countered_ && t >= hitAt_ + 0.16f) {
        countered_ = true;
        screen_.animations().showHp(unit_, std::max(0, attackerHp_ - counter_));
        if (counter_ > 0) land(from_, counter_, sf::Color(255, 160, 60), 45.f);
    }
}

sf::Vector2f AttackAnimation::shellAt(float s) const {
    const sf::Vector2f a = tileCenter(from_), b = tileCenter(to_);
    // Shells in a salvo fly on slightly different arcs, so you can see each one.
    const float lift = batch ? 0.8f + 0.2f * static_cast<float>(seq % 3) : 1.f;
    return arcPoint(a, b, s, lift);
}

void AttackAnimation::drawBelowUnits(MapCanvas& canvas, Batch& batch) const {
    if (unseen) return;  // nobody saw where it came from
    if (!ranged_) {
        const sf::Vector2f a = tileCenter(from_), b = tileCenter(to_);
        canvas.line(batch, a, b, 5.f, sf::Color(0, 0, 0, 170));
        canvas.line(batch, a, b, 3.f, sf::Color(255, 70, 50, 240));
        return;
    }
    constexpr int kSeg = 16;  // every other one drawn: a dashed arc
    for (int k = 0; k < kSeg; k += 2) {
        const sf::Vector2f p0 = shellAt(static_cast<float>(k) / kSeg);
        const sf::Vector2f p1 = shellAt(static_cast<float>(k + 1) / kSeg);
        canvas.line(batch, p0, p1, 4.f, sf::Color(0, 0, 0, 150));
        canvas.line(batch, p0, p1, 2.f, sf::Color(255, 140, 60, 230));
    }
}

void AttackAnimation::drawFrames(MapCanvas& canvas, Batch& batch) const {
    if (!unseen) canvas.frameTile(batch, from_, blinkingTeamColor(), 2.f);
    canvas.frameTile(batch, to_, sf::Color(255, 60, 40, static_cast<uint8_t>(255 * blink())), 2.f);
}

void AttackAnimation::drawAboveUnits(MapCanvas& canvas, Batch& batch) const {
    if (!ranged_) return;
    auto dot = [&](sf::Vector2f middle, float r, sf::Color c) {
        canvas.fill(batch, {middle - sf::Vector2f{r, r}, {2.f * r, 2.f * r}}, c);
    };
    constexpr float kLaunch = 0.04f;
    if (t < 0.1f) {  // the muzzle flash
        const sf::Vector2f m = shellAt(0.06f);
        dot(m, 4.f, sf::Color(255, 210, 90, 230));
        dot(m, 2.f, sf::Color(255, 255, 230));
    }
    if (t < kLaunch || t >= hitAt_) return;
    const float s = (t - kLaunch) / (hitAt_ - kLaunch);
    for (int k = 4; k >= 1; --k)  // smoke behind it
        dot(shellAt(std::max(0.f, s - 0.03f * static_cast<float>(k))), 1.5f + static_cast<float>(k) * 1.f,
            sf::Color(210, 210, 210, static_cast<uint8_t>(160 - 40 * k)));
    const sf::Vector2f q = shellAt(s);
    dot(q, 6.f, sf::Color(255, 160, 40, 90));
    dot(q, 4.f, sf::Color(30, 30, 30));
    dot(q, 2.f, sf::Color(255, 220, 110));
}

void AttackAnimation::nudge(int unit, sf::Vector2f& pos) const {
    if (unit == unit_) {
        const sf::Vector2f dir = at(to_) - at(from_);
        const float len = std::max(1.f, std::hypot(dir.x, dir.y));
        if (ranged_) {
            pos -= dir / len * (3.f * std::max(0.f, 1.f - t / 0.12f));  // recoil
        } else {
            const float f = t < hitAt_ ? t / hitAt_ : std::max(0.f, 1.f - (t - hitAt_) / 0.12f);
            pos += dir / len * (7.f * f);
        }
    } else if (unit == target_ && t > hitAt_ && t < hitAt_ + 0.16f) {
        pos.x += std::sin(t * 90.f) * 2.f;
    }
}

}  // namespace im
