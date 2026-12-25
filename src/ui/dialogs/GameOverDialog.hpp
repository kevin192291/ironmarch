#pragma once

#include "ui/dialogs/Dialog.hpp"

namespace im {

// Who won, and how everyone did.
class GameOverDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "gameover"; }
    void draw() override;
    bool closesOnEscape() const override { return false; }
};

}  // namespace im
