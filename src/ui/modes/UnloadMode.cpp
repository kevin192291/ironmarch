#include "ui/modes/UnloadMode.hpp"

#include "ui/GameScreen.hpp"
#include "ui/UnitOrders.hpp"
#include "ui/modes/MoveMode.hpp"

namespace im {

const Unit* UnloadMode::passenger() const { return screen_.orders().passenger(passenger_); }

MoveMap UnloadMode::findMoves(const Unit& transport) const { return game().unloadMap(transport, *passenger()); }

void UnloadMode::click(P t) {
    const Unit* there = game().unitAt(t, viewer());
    if (screen_.reach().moves.canStop(t)) screen_.orders().unload(passenger_, t);
    else if (t == selected()->pos()) cancel();
    else if (there && there->owner() == viewer() && !game().cityAt(t) && game().canAct(*there)) screen_.select(there->id());
    else refuse("It cannot get there this turn: pick one of the blue tiles, or press Esc.");
}

bool UnloadMode::cancel() {
    screen_.startMode<MoveMode>();
    return true;
}

std::string UnloadMode::hint(P hover) {
    const Unit* off = passenger();
    if (!off) return "";
    const MoveMap& moves = screen_.reach().moves;
    if (!moves.canStop(hover)) return "Where should the " + off->name() + " go? Click a blue tile. U: the next one aboard. Esc: cancel.";
    const City* c = game().cityAt(hover);
    return "Click to send the " + off->name() + " " + (c ? "into " + c->name() : std::string("here")) + ": " +
           std::to_string(off->movesLeft() - moves.costTo(hover)) + " of its " + std::to_string(off->movesLeft()) + " movement will be left.";
}

}  // namespace im
