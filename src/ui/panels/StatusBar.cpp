#include "ui/panels/StatusBar.hpp"

namespace im {

void StatusBar::draw(sf::FloatRect area, const std::string& hint) {
    ui_.bevel(area, true);
    const sf::FloatRect inner{{area.position.x + 2.f, area.position.y + 2.f}, {area.size.x - 4.f, area.size.y - 4.f}};
    ui_.sunken(inner, pal::Face);
    const bool showStatus = seconds_ > 0.f && !status_.empty();
    ui_.text(showStatus ? status_ : hint, inner.position.x + 5.f, inner.position.y, 11, showStatus ? pal::Bad : pal::Text);
}

}  // namespace im
