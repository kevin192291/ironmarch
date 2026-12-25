#pragma once

#include "ui/ScreenPart.hpp"

namespace im {

// Across the top: the menu buttons, the turn, credits, research, and whose turn it is.
class TopBar final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;
    void draw(sf::FloatRect area);
};

}  // namespace im
