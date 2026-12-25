#pragma once

#include <string>

#include "ui/ScreenPart.hpp"

namespace im {

// Across the bottom: what just happened for a few seconds (in red), else what a click would do.
class StatusBar final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;
    void draw(sf::FloatRect area, const std::string& hint);
    void say(const std::string& text) {
        status_ = text;
        seconds_ = 4.f;
    }
    void hush() { seconds_ = 0.f; }
    void update(float dt) {
        if (seconds_ > 0.f) seconds_ -= dt;
    }

private:
    std::string status_;
    float seconds_ = 0.f;  // how much longer to show it
};

}  // namespace im
