#pragma once

#include "ui/animations/Animation.hpp"

namespace im {

// A unit walks (or flies) its path, leaving a trail in its owner's colour.
class MoveAnimation final : public Animation {
public:
    MoveAnimation(GameScreen& screen, const GameEvent& event);

    void begin() override;
    std::string caption() const override;
    void drawBelowUnits(MapCanvas& canvas, Batch& batch) const override;
    void drawFrames(MapCanvas& canvas, Batch& batch) const override;
    bool carries(int unit, sf::Vector2f& pos, P& tile) const override;

private:
    float stepsDone() const;

    std::vector<P> path_;  // every tile from start to end
};

}  // namespace im
