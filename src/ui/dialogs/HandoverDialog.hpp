#pragma once

#include "ui/dialogs/Dialog.hpp"

namespace im {

// Between two people at one computer: covers the map until the next one is ready.
class HandoverDialog final : public Dialog {
public:
    using Dialog::Dialog;
    const char* name() const override { return "handover"; }
    void draw() override;
    bool closesOnEscape() const override { return false; }
};

}  // namespace im
