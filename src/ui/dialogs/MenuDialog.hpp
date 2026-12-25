#pragma once

#include "ui/dialogs/Dialog.hpp"

namespace im {

// The game menu: save, load, the speed of enemy moves, and the way out.
class MenuDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "menu"; }
    void draw() override;
};

}  // namespace im
