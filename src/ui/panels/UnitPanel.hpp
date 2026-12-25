#pragma once

#include "ui/ScreenPart.hpp"

namespace im {

class UnitOrders;

// The selected unit, with a button for each order it can take. Without one: what to do next.
class UnitPanel final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;
    float draw(float x, float y, float w);  // returns its height

private:
    // Rows of buttons that only some units have.
    struct Extras {
        bool carrier, minesOpener, canBoard, squad;
        float height() const { return (squad ? 22.f : 0.f) + (canBoard ? 22.f : 0.f) + (carrier ? 40.f : 0.f) + (minesOpener ? 22.f : 0.f); }
    };
    void drawFacts(const Unit& unit, float x, float y, float w);
    std::string stateOf(const Unit& unit) const;
    void drawButtons(const Unit& unit, const Extras& extras, float x, float y, float w);
    void drawCargo(const Unit& transport, float x, float y, float w);
    void drawWithoutUnit(float x, float y, float w, float h);
};

}  // namespace im
