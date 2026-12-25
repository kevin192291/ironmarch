#include "ui/modes/MoveMode.hpp"

#include "ui/GameScreen.hpp"
#include "ui/UnitOrders.hpp"

namespace im {

void MoveMode::click(P t) {
    const Game& g = game();
    const Unit* su = selected();
    const Unit* there = g.unitAt(t, viewer());
    // With a unit selected: attack a red target, or move to a blue tile (your cities included).
    if (su && isTarget(t)) return screen_.orders().attack(t);
    if (su && su->pos() != t && screen_.reach().moves.canStop(t)) return screen_.orders().move(t);
    // Any other click on a city opens the city window. Units inside are picked from its list.
    if (const City* c = g.cityAt(t)) {
        screen_.deselect();
        return screen_.openCity(c->id());
    }
    // So does a click on a mine, unless a unit stands there that has other things to do.
    if (opensMine(t)) {
        screen_.deselect();
        return screen_.openMine(g.map.at(t).mine);
    }
    if (su && su->pos() == t) return screen_.deselect();
    if (there && there->owner() == viewer()) {
        if (g.canAct(*there)) return screen_.select(there->id());
        screen_.deselect();
        return setStatus("This " + there->name() + " has finished for this turn.");
    }
    if (!su) return;
    if (there && !su->canTarget(*there)) refuse(there->isAir() ? "Only an AA Tank can hit aircraft." : "The " + su->name() + " cannot attack ground units.");
    else if (there) refuse("That enemy is out of reach this turn.");
    else refuse("Out of range: pick one of the blue tiles, or right-click to cancel.");
}

bool MoveMode::opensMine(P t) const {
    if (!game().mineAt(t)) return false;
    const Unit* there = game().unitAt(t, viewer());
    return !there || game().workedMine(*there) || (there->owner() != viewer() && !selected());
}

std::string MoveMode::hint(P hover) {
    const Unit* su = selected();
    if (!su) return hintWithoutUnit(hover);
    if (hover == kNoPos) return hintForUnit(*su);
    if (std::string attack = attackHint(hover); !attack.empty()) return attack;
    if (screen_.reach().moves.canStop(hover)) return hintForMove(*su, hover);
    if (const City* c = game().cityAt(hover)) {
        if (hover == su->pos() || c->owner() == viewer()) return "Click to open " + c->name() + ".";
        return "Out of reach this turn. Click to look at " + c->name() + ".";
    }
    if (opensMine(hover)) return "Click to look at the " + std::string(game().mineAt(hover)->name()) + ".";
    if (hover == su->pos()) return "Click again to cancel the selection.";
    return "Out of range this turn. Blue tiles are reachable.";
}

std::string MoveMode::hintForUnit(const Unit& u) const {
    const Game& g = game();
    const std::string left = std::to_string(u.movesLeft());
    std::string hint;
    if (g.openableMine(u) >= 0)
        hint = "Press B to open the mine with this Bulldozer.";
    else if (const Mine* m = g.workedMine(u))
        hint = "This Truck brings in +" + std::to_string(m->yield()) + " credits every turn while it stays here.";
    else if (u.capacity() > 0)
        hint = u.name() + ": click a blue tile to fly there. L: load the units beside it. U: send units out (" + std::to_string(u.cargo().size()) + "/" +
               std::to_string(u.capacity()) + " aboard). " + left + " tiles left to fly this turn.";
    else if (!u.hasMoved())
        hint = u.name() + " selected: click a blue tile to move, or a red enemy to attack (F: aim). Right-click cancels.";
    else if (u.movesLeft() > 0)
        hint = u.name() + " can still move " + left + ": click a blue tile, or a red enemy to attack. Space finishes.";
    else
        hint = u.name() + " has moved: click a red enemy to attack, or press Space to finish.";
    if (const size_t n = screen_.reach().squad.size(); n >= 2) hint += " G: all " + std::to_string(n) + " here attack together.";
    return hint;
}

std::string MoveMode::hintForMove(const Unit& u, P hover) const {
    const Game& g = game();
    const City* c = g.cityAt(hover);
    const Unit* there = g.unitAt(hover, viewer());
    const Mine* m = g.mineAt(hover);
    if (m && u.haulsFromMines())
        return m->open ? "Click to work this mine: +" + std::to_string(m->yield()) + " credits a turn." : "A Bulldozer has to open this mine before a Truck can work it.";
    if (m && u.opensMines() && !m->open) return "Click to move here, then press B to open the mine.";
    if (!c && there && there->owner() == viewer())
        return "Click to board the " + there->name() + " (" + std::to_string(there->cargo().size()) + "/" + std::to_string(there->capacity()) + " aboard).";
    if (u.isAir() && !c) {
        if (u.isStealth())
            for (const Player& p : g.players)
                if (p.id != viewer() && p.alive && g.canSeeAt(p.id, u, hover)) return "Click to fly here. Careful: the Radar of the " + p.empire + " would see it.";
        return "Click to fly here.";
    }
    const std::string defence = "+" + std::to_string(g.defensePct(hover)) + "%.";
    if (!c) return "Click to move here. Defence on this tile: " + defence;
    if (c->owner() == viewer())
        return "Click to move into " + c->name() + " (" + std::to_string(g.unitsAt(hover, viewer()).size()) + " units inside). Defence " + defence;
    return std::string("Click to move here and ") + (c->owner() < 0 ? "claim " : "capture ") + c->name() + " (+" + std::to_string(c->tax()) + " credits a turn).";
}

std::string MoveMode::hintWithoutUnit(P hover) const {
    const Game& g = game();
    if (const City* c = hover != kNoPos ? g.cityAt(hover) : nullptr) {
        if (c->owner() != viewer()) return "Click to look at " + c->name() + (c->owner() < 0 ? " (neutral: walk a unit in to claim it)." : ".");
        const size_t n = g.unitsAt(hover, viewer()).size();
        return "Click to open " + c->name() + ": build, recruit" +
               (n > 0 ? ", and give orders to the " + std::to_string(n) + (n == 1 ? " unit" : " units") + " inside." : ".");
    }
    if (hover != kNoPos && opensMine(hover)) {
        const Mine& m = *g.mineAt(hover);
        const Unit* truck = g.truckAt(m);
        return std::string("Click to look at the ") + m.name() +
               (!m.open ? " (closed: a Bulldozer can open it)." : !truck ? " (open: it needs a Truck)." : truck->owner() == viewer() ? " your Truck is working." : " a rival is working.");
    }
    if (const Unit* u = hover != kNoPos ? g.unitAt(hover, viewer()) : nullptr; u && u->owner() == viewer())
        return g.canAct(*u) ? "Click to select this unit." : "This unit has finished for this turn.";
    return "Click one of your units to select it (bright ones can still act). Click your city to recruit and build.";
}

}  // namespace im
