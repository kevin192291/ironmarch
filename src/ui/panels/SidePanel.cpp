#include "ui/panels/SidePanel.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreen.hpp"
#include "ui/dialogs/GameOverDialog.hpp"

namespace im {

void SidePanel::draw(sf::FloatRect area) {
    ui_.bevel(area, true);
    const float x = area.position.x + 5.f;
    const float w = area.size.x - 10.f;
    const float bottom = area.position.y + area.size.y;
    float y = area.position.y + 4.f;
    y += unit_.draw(x, y, w) + 3.f;
    y += tile_.draw(x, y, w) + 3.f;
    messages_.draw({{x, y}, {w, std::max(40.f, bottom - 40.f - y)}});
    drawEndTurnButton({{x, bottom - 36.f}, {w, 32.f}});
}

void SidePanel::drawEndTurnButton(sf::FloatRect r) {
    if (game().over) {
        if (ui_.button(r, "Game over")) screen_.open<GameOverDialog>();
        return;
    }
    const bool flash = canCommand() && game().readyUnits(viewer()) == 0 && std::fmod(time(), 1.f) < 0.5f;
    if (ui_.button(r, flash ? "> End Turn <" : "End Turn (Enter)", canCommand())) screen_.requestEndTurn();
}

}  // namespace im
