#include "ui/dialogs/ConfirmEndDialog.hpp"

#include "ui/GameScreen.hpp"

namespace im {

void ConfirmEndDialog::draw() {
    const int ready = game().readyUnits(viewer());
    const sf::FloatRect cr = ui_.window(centered(330.f, 112.f), "End turn?");
    ui_.text(std::to_string(ready) + " of your units can still act.", cr.position.x + 10.f,
             cr.position.y + 10.f, 12, pal::Text, Align::Left, true);
    ui_.text("End your turn anyway?", cr.position.x + 10.f, cr.position.y + 28.f, 12);
    const float by = cr.position.y + cr.size.y - 30.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {140.f, 24.f}}, "End turn") || enterPressed()) {
        dismiss();
        screen_.endTurn();
        return;
    }
    if (ui_.button({{cr.position.x + cr.size.x - 150.f, by}, {140.f, 24.f}}, "Keep playing")) dismiss();
}

}  // namespace im
