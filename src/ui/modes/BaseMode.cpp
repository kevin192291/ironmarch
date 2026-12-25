#include "ui/modes/BaseMode.hpp"

#include <algorithm>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"

namespace im {

using namespace screen;

void BaseMode::look(P tile) {
    if (tile == tile_) return;
    tile_ = tile;
    why_.clear();
    ok_ = game().canFoundBase(tile, &why_);
}

void BaseMode::click(P tile) {
    look(tile);
    if (!ok_) return refuse(why_);
    tile_ = kNoPos;  // the map is about to change
    screen_.foundBase(tile);
}

std::string BaseMode::hint(P hover) {
    if (hover == kNoPos) return "Move the mouse over the map to choose where your base stands. The mouse wheel zooms.";
    look(hover);
    return ok_ ? "Click to found your base here." : why_;
}

void BaseMode::drawLabels(MapCanvas& canvas) {
    const P hover = screen_.hover();
    if (!game().placing || hover == kNoPos || screen_.dialogOpen()) return;
    look(hover);
    const float side = std::max(kT, 24.f / canvas.camera().canvasScale());  // large enough to read in the overview too
    const float edge = side / 14.f;
    const sf::Vector2f mid = tileCenter(hover);
    const sf::Vector2f corner = mid - sf::Vector2f{side, side} / 2.f;
    Batch batch;
    canvas.fill(batch, {corner, {side, side}}, sf::Color::White);
    canvas.fill(batch, {corner + sf::Vector2f{edge, edge}, {side - 2.f * edge, side - 2.f * edge}}, ok_ ? sf::Color(30, 140, 50, 235) : sf::Color(170, 40, 34, 235));
    canvas.draw(batch);
    canvas.letter("B", mid, side * 0.8f, sf::Color::White);
}

}  // namespace im
