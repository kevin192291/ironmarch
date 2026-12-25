#pragma once

#include "ui/panels/MessagePanel.hpp"
#include "ui/panels/TilePanel.hpp"
#include "ui/panels/UnitPanel.hpp"

namespace im {

// The right-hand side of the screen: three panels one under the other, and the End Turn button. To add a
// panel, give it a draw(x, y, w) that returns its height, and call it from draw().
class SidePanel final : public ScreenPart {
public:
    explicit SidePanel(GameScreen& screen) : ScreenPart(screen), unit_(screen), tile_(screen), messages_(screen) {}
    void draw(sf::FloatRect area);

private:
    void drawEndTurnButton(sf::FloatRect r);

    UnitPanel unit_;
    TilePanel tile_;
    MessagePanel messages_;
};

}  // namespace im
