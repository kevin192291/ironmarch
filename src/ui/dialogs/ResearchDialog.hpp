#pragma once

#include <map>
#include <vector>

#include "ui/dialogs/Dialog.hpp"

namespace im {

// The tree of units: which are known, and which to discover next. A unit's place in it comes from its stats().
class ResearchDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "research"; }
    void draw() override;
    void closing() override;
    sf::Vector2f rowOf(int unitType) const override;

private:
    struct Slot {
        int type, col, row;
    };
    static std::vector<Slot> layOut();  // units that name no place get the first free one
    bool discover(int unitType);        // spends a new University on this unit

    std::map<int, sf::FloatRect> boxes_;  // by unit type
};

}  // namespace im
