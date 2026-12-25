#include "ui/dialogs/Dialog.hpp"

#include <algorithm>
#include <cmath>

#include "ui/GameScreen.hpp"

namespace im {

void Dialog::dismiss() { screen_.closeDialog(*this); }

bool Dialog::enterPressed() const { return !fresh_ && input().hit(sf::Keyboard::Key::Enter); }

sf::FloatRect Dialog::centered(float w, float h) const {
    const sf::Vector2f screen = ui_.size();
    w = std::min(w, screen.x - 8.f);
    h = std::min(h, screen.y - 8.f);
    return {{std::round((screen.x - w) / 2.f), std::round((screen.y - h) / 2.f)}, {w, h}};
}

bool Dialog::closeButton(sf::FloatRect inside, const char* label) {
    return ui_.button({{inside.position.x + inside.size.x - 84.f, inside.position.y + inside.size.y - 22.f}, {80.f, 20.f}}, label);
}

}  // namespace im
