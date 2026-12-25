#pragma once

#include "ui/ScreenPart.hpp"

namespace im {

// The latest messages, newest at the bottom. Clicking one shows where it happened.
class MessagePanel final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;
    void draw(sf::FloatRect area);

private:
    int scroll_ = 0;  // lines up from the newest
};

}  // namespace im
