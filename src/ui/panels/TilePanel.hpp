#pragma once

#include "core/Geometry.hpp"
#include "ui/ScreenPart.hpp"

namespace im {

class City;

// The tile under the mouse, or the one clicked last: the land or city, and the units on it.
class TilePanel final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;
    float draw(float x, float y, float w);  // returns its height

private:
    // Both return where the next line goes.
    float drawCity(const City& c, float x, float y, float w);
    float drawLand(P tile, float x, float y, float w);
    void drawUnits(P tile, float x, float y, float w);
};

}  // namespace im
