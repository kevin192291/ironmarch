#pragma once
// MapMode: what the map does with the mouse at the moment. One is active at a time (GameScreen::mode()):
//
//   MapMode
//    ├─ MoveMode    the usual one: select units, move them, attack
//    ├─ AimMode     shows how far the unit can hit; clicks only fire
//    ├─ UnloadMode  chooses where a unit aboard a transport goes
//    └─ BaseMode    before the first turn: chooses where the capital stands
//
// To add a kind of order that needs a click on the map, derive a mode, and start it with
// GameScreen::setMode() from a key or a button.

#include <string>
#include <vector>

#include "core/Geometry.hpp"
#include "game/Game.hpp"
#include "ui/ScreenPart.hpp"
#include "ui/map/MapCanvas.hpp"

namespace im {

class MapMode : public ScreenPart {
public:
    using ScreenPart::ScreenPart;

    virtual void click(P tile) = 0;
    // Esc or a right-click. True if that ended the mode; false lets the screen deselect the unit.
    virtual bool cancel() { return false; }
    // The status bar's text: what would a click on `hover` do? (kNoPos: the mouse is elsewhere.)
    virtual std::string hint(P hover) = 0;

    // ---- with a unit selected, worked out anew every frame
    virtual MoveMap findMoves(const Unit& unit) const { return game().moveMap(unit); }
    virtual std::vector<P> findTargets(const Unit& unit, const MoveMap& moves) const { return game().attackTargets(unit, moves); }
    virtual void refresh(const Unit&) {}
    virtual bool isStillPossible() const { return true; }  // false: back to MoveMode
    virtual bool endsWhenBusy() const { return false; }    // does an animation or an enemy turn end it?

    // ---- drawing
    virtual void drawRanges(MapCanvas&, Batch& /*belowUnits*/, Batch& /*aboveUnits*/) {}
    virtual void drawLabels(MapCanvas&) {}
    virtual bool framesHoveredTile() const { return true; }

    // ---- for the panels, and for tests
    virtual bool isAiming() const { return false; }
    virtual bool isAimingTogether() const { return false; }
    virtual int passengerToUnload() const { return -1; }

protected:
    // Blue where the unit can go, red for what it can attack, and the way to the tile under the mouse.
    void drawReach(MapCanvas& canvas, Batch& batch) const;
    // If a click on `hover` would attack: what that would do, as a hint and a tooltip. Else "".
    std::string attackHint(P hover) const;
    bool isTarget(P tile) const;
};

}  // namespace im
