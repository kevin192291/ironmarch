#pragma once

#include "ui/dialogs/Dialog.hpp"

namespace im {

// How to play, on one page.
class HelpDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "help"; }
    void draw() override;
};

}  // namespace im
