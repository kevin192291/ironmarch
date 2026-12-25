#pragma once

#include "ui/modes/MapMode.hpp"

namespace im {

// Before the first turn: the player chooses where their capital stands. The tile under the mouse shows a B,
// green where a base can stand and red where not.
class BaseMode final : public MapMode {
public:
    using MapMode::MapMode;

    void click(P tile) override;
    std::string hint(P hover) override;
    void drawLabels(MapCanvas& canvas) override;
    bool framesHoveredTile() const override { return false; }

private:
    void look(P tile);

    P tile_ = kNoPos;  // the one looked at last, and whether it will do
    bool ok_ = false;
    std::string why_;
};

}  // namespace im
