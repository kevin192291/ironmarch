#pragma once

#include "ui/modes/MapMode.hpp"

namespace im {

// Chooses where a unit aboard the selected transport goes: the blue tiles are those it can walk to from there.
class UnloadMode final : public MapMode {
public:
    UnloadMode(GameScreen& screen, int passenger) : MapMode(screen), passenger_(passenger) {}

    void click(P tile) override;
    bool cancel() override;
    std::string hint(P hover) override;
    MoveMap findMoves(const Unit& transport) const override;
    std::vector<P> findTargets(const Unit&, const MoveMap&) const override { return {}; }
    bool isStillPossible() const override { return passenger() != nullptr; }
    void drawRanges(MapCanvas& canvas, Batch& below, Batch&) override { drawReach(canvas, below); }
    int passengerToUnload() const override { return passenger_; }

private:
    const Unit* passenger() const;

    int passenger_;
};

}  // namespace im
