#pragma once

#include "ui/dialogs/Dialog.hpp"

namespace im {

// Asks before a turn ends while units can still act.
class ConfirmEndDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "confirmend"; }
    void draw() override;
};

}  // namespace im
