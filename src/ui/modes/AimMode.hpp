#pragma once

#include "ui/modes/MapMode.hpp"

namespace im {

// Attack mode: shades everywhere the unit can hit this turn and puts a crosshair on each enemy there. Clicks
// only fire. Together: every ready unit of its kind in the same city fires at the clicked enemy.
class AimMode final : public MapMode {
public:
    AimMode(GameScreen& screen, bool together) : MapMode(screen), together_(together) {}

    void click(P tile) override;
    bool cancel() override;
    std::string hint(P hover) override;
    void refresh(const Unit& unit) override;
    bool endsWhenBusy() const override { return true; }
    void drawRanges(MapCanvas& canvas, Batch& below, Batch& above) override;
    void drawLabels(MapCanvas& canvas) override;
    bool framesHoveredTile() const override { return false; }
    bool isAiming() const override { return true; }
    bool isAimingTogether() const override { return together_; }

private:
    void computeZone(const Unit& unit);
    bool inZone(P p) const;
    std::string volleyHint(P hover) const;
    void drawTrajectory(MapCanvas& canvas, Batch& batch, P from, P to) const;

    bool together_;
    // Tiles the unit can hit this turn, in a box around it.
    std::vector<char> zone_;
    P corner_ = kNoPos;
    int width_ = 0;
};

}  // namespace im
