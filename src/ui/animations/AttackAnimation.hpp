#pragma once

#include "ui/animations/Animation.hpp"

namespace im {

// One unit attacks another: it lunges, or a shell flies over; then the target strikes back if it can.
class AttackAnimation final : public Animation {
public:
    AttackAnimation(GameScreen& screen, const GameEvent& event, bool ranged);

    void begin() override;
    void advance() override;
    std::string caption() const override;
    void drawBelowUnits(MapCanvas& canvas, Batch& batch) const override;
    void drawFrames(MapCanvas& canvas, Batch& batch) const override;
    void drawAboveUnits(MapCanvas& canvas, Batch& batch) const override;
    void nudge(int unit, sf::Vector2f& pos) const override;
    bool isFight(int unit) const override { return unit == unit_ || unit == target_; }
    bool isAttack() const override { return true; }

    float landsAt() const { return delay + hitAt_; }  // when the blow lands, counted from the batch's start

private:
    sf::Vector2f shellAt(float s) const;  // where the shell is, for s from 0 (fired) to 1 (lands)
    void land(P where, int damage, sf::Color c, float volume) const;

    int target_;
    int damage_;
    int counter_;  // damage of the blow struck back
    int attackerHp_, targetHp_;  // before it
    bool ranged_;
    float hitAt_;  // when the blow lands
    bool hit_ = false;
    bool countered_ = false;
};

}  // namespace im
