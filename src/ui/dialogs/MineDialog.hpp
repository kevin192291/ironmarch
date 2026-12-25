#pragma once

#include <map>
#include <vector>

#include "ui/dialogs/Dialog.hpp"

namespace im {

struct Mine;

// A mine: what it makes, who is working it, and the factory that can be added to it.
class MineDialog final : public Dialog {
public:
    MineDialog(GameScreen& screen, int mine) : Dialog(screen), mine_(mine) {}
    const char* name() const override { return "mine"; }
    void draw() override;
    sf::Vector2f rowOf(int unit) const override;

private:
    // Each draws one part of the window.
    void drawSummary(const Mine& m);
    void drawUnits(const Mine& m);
    void drawFactory(const Mine& m);
    void drawBottomButtons();
    void showNeighbour(int direction);
    std::vector<int> workedMines() const;  // the viewer's

    int mine_;
    sf::FloatRect inside_;  // the window without its frame
    bool close_ = false;
    std::map<int, sf::FloatRect> rows_;  // by unit
};

}  // namespace im
