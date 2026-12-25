#include "ui/dialogs/HandoverDialog.hpp"

#include "game/Game.hpp"

namespace im {

void HandoverDialog::draw() {
    const Player& pl = me();
    const sf::FloatRect cr = ui_.window(centered(360.f, 130.f), "Turn " + std::to_string(game().turn));
    ui_.rect({{cr.position.x + 10.f, cr.position.y + 12.f}, {16.f, 16.f}}, kPlayerColors[pl.color]);
    ui_.text(pl.name + " of the " + pl.empire, cr.position.x + 34.f, cr.position.y + 11.f, 13, pal::Text, Align::Left, true);
    ui_.text("It is your turn.", cr.position.x + 10.f, cr.position.y + 38.f, 12);
    if (ui_.button({{cr.position.x + cr.size.x / 2.f - 60.f, cr.position.y + cr.size.y - 32.f}, {120.f, 26.f}}, "Begin turn") ||
        (enterPressed()))
        dismiss();
}

}  // namespace im
