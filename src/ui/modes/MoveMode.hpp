#pragma once

#include "ui/modes/MapMode.hpp"

namespace im {

// The usual mode: click a unit to select it, a blue tile to move there, a red enemy to attack, a city to open it.
class MoveMode final : public MapMode {
public:
    using MapMode::MapMode;

    void click(P tile) override;
    std::string hint(P hover) override;
    void drawRanges(MapCanvas& canvas, Batch& below, Batch&) override { drawReach(canvas, below); }

private:
    bool opensMine(P tile) const;  // would a click there open the window of a mine?
    std::string hintForUnit(const Unit& unit) const;               // with the mouse elsewhere
    std::string hintForMove(const Unit& unit, P hover) const;      // over a tile it can go to
    std::string hintWithoutUnit(P hover) const;
};

}  // namespace im
