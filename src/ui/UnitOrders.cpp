#include "ui/UnitOrders.hpp"

#include "ui/GameScreen.hpp"
#include "ui/UnitText.hpp"
#include "ui/animations/AnimationPlayer.hpp"
#include "ui/modes/AimMode.hpp"
#include "ui/modes/MoveMode.hpp"
#include "ui/modes/UnloadMode.hpp"

namespace im {

void UnitOrders::move(P t) {
    const int uid = screen_.selectedId();
    if (!game().move(uid, t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    screen_.playEvents();
    const Unit* u = game().unit(uid);
    if (!u || u->isDone()) screen_.deselect();
    else if (game().openableMine(*u) >= 0) setStatus("The Bulldozer is at the mine: press B to open it.");
    else if (u->haulsFromMines() && game().mineAt(u->pos()))
        setStatus(game().workedMine(*u) ? "The Truck now works this mine: +" + std::to_string(game().workedMine(*u)->yield()) + " credits every turn while it stays."
                                     : "This mine is still closed: a Bulldozer has to open it first.");
    else if (u->capacity() > 0)
        setStatus("Moved, " + std::to_string(u->movesLeft()) + " tiles left to fly. U unloads the units aboard, L loads the ones beside it.");
    else if (u->movesLeft() > 0) setStatus("The " + u->name() + " can go on: " + std::to_string(u->movesLeft()) + " movement left. Space finishes.");
    else setStatus("Moved. You can still attack a red target, or press Space to finish.");
}

void UnitOrders::finish() {
    const Unit* su = selected();
    if (!su || !canCommand()) return;
    game().wait(su->id());
    screen_.deselect();
}

// ---------------------------------------------------------------- attacking

void UnitOrders::attack(P t) {
    if (!game().attack(screen_.selectedId(), t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    screen_.playEvents();
    screen_.deselect();
}

void UnitOrders::volley(P t) {
    const Unit* su = selected();
    if (!su) return;
    const int type = su->type();
    const P from = su->pos();
    const Unit* tu = game().unitAt(t);
    const std::string targetName = tu ? "the " + screen_.animations().unitLabel(tu->id()) : "the enemy";
    const VolleyResult r = game().volley(su->id(), t);
    if (r.shots == 0) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    screen_.playEvents(true);
    screen_.deselect();
    // Say what happened, then keep the rest of the squad ready to aim at the next enemy.
    const bool gun = unitKind(type).isRanged();
    std::string msg = std::to_string(r.shots) + " " + plural(type, r.shots) + (gun ? " fired" : " attacked");
    if (r.left == 0) msg += r.destroyed > 1 ? ": all " + std::to_string(r.destroyed) + " enemies there destroyed." : ": " + targetName + " is destroyed.";
    else if (r.destroyed > 0) msg += ": " + std::to_string(r.destroyed) + " destroyed, " + std::to_string(r.left) + " left there.";
    else msg += ": " + targetName + " is down to " + std::to_string(r.hpLeft) + " HP.";
    if (r.lost > 0) msg += " You lost " + std::to_string(r.lost) + (r.lost == 1 ? " unit." : " units.");
    keepAiming(type, from, msg);
    setStatus(msg);
}

// After a volley: the rest of the squad stays ready, and aims at the next enemy if there is one in range.
void UnitOrders::keepAiming(int type, P from, std::string& report) {
    Game& g = game();
    std::vector<int> rest;
    g.units.eachAt(from, [&](const Unit& u) {
        if (u.owner() == viewer() && u.type() == type && g.canAct(u)) rest.push_back(u.id());
    });
    if (rest.empty()) return;
    const Unit& next = *g.unit(g.squad(*g.unit(rest.front())).front());
    const bool more = !g.attackTargets(next).empty();
    using ReAim = GameScreen::ReAim;
    screen_.selectLater(next.id(), !more ? ReAim::No : rest.size() >= 2 ? ReAim::Together : ReAim::Alone);
    screen_.inspect(from);
    report += " " + std::to_string(rest.size()) + " still ready" + (more ? ": pick the next target." : ".");
}

void UnitOrders::toggleAim(bool together) {
    if (!selected()) return;
    const MapMode& mode = screen_.mode();
    if (mode.isAiming() && mode.isAimingTogether() == together) stopAiming();
    else aim(together);
}

void UnitOrders::stopAiming() { screen_.startMode<MoveMode>(); }

void UnitOrders::aim(bool together) {
    const Unit* su = selected();
    if (!su) return;
    const Unit& info = unitKind(su->type());
    if (!canCommand() || !game().canAct(*su)) {
        refuse("The " + info.name() + " has finished for this turn.");
        return;
    }
    if (info.attack() <= 0) {
        refuse("The " + info.name() + " is unarmed.");
        return;
    }
    if (info.isGun() && su->hasMoved()) {
        refuse("The " + info.name() + " has moved this turn: guns cannot fire after moving.");
        return;
    }
    const int n = static_cast<int>(game().squad(*su).size());
    if (together && n < 2) {
        refuse(std::string("No other ready ") + info.name() + " here to attack with. Attack together works with several of one type in a city.");
        return;
    }
    screen_.startMode<AimMode>(together);
    snd_.play(Sfx::Click, 40.f);
    const bool any = !game().attackTargets(*su, game().moveMap(*su)).empty();
    if (!any)
        setStatus(std::string("Attack: no enemy in range. The shaded area shows where the ") + info.name() + " can hit.");
    else if (together)
        setStatus("All " + std::to_string(n) + " " + plural(su->type(), n) + " aim together: click an enemy with a crosshair and they " +
                  (info.isRanged() ? "fire" : "attack") + " until it is destroyed. F: one at a time.");
    else
        setStatus("Attack: click an enemy marked with a crosshair. Esc or right-click goes back to moving.");
}

// ---------------------------------------------------------------- transports

void UnitOrders::load() {
    const Unit* su = selected();
    if (!su || !canCommand()) return;
    if (su->capacity() > 0) {
        int n = 0;
        for (int uid : game().boardable(*su)) n += game().board(uid, su->id()) ? 1 : 0;
        if (n == 0) {
            refuse(su->room() <= 0 ? "The " + su->name() + " is full." : "No ground unit is in the same city or beside the " + su->name() + ".");
            return;
        }
        screen_.playEvents();
        setStatus(std::to_string(n) + (n == 1 ? " unit" : " units") + " loaded: " + std::to_string(su->cargo().size()) + " of " + std::to_string(su->capacity()) + " aboard.");
        return;
    }
    const Unit* t = game().transportFor(*su);
    if (!t) {
        refuse(su->isAir() ? "Aircraft cannot board a transport." : "There is no transport with room beside this unit.");
        return;
    }
    const int tid = t->id();
    if (!game().board(su->id(), tid)) return;
    screen_.playEvents();
    screen_.select(tid);
    setStatus("Aboard. Fly the " + game().unit(tid)->name() + " on (" + std::to_string(game().unit(tid)->movesLeft()) + " tiles left), then press U to unload.");
}

const Unit* UnitOrders::passenger(int id) const {
    if (const Unit* su = selected())
        for (const auto& c : su->cargo())
            if (c->id() == id) return c.get();
    return nullptr;
}

bool UnitOrders::canGetOff(const Unit& passenger) const { return !game().unloadMap(*selected(), passenger).stops().empty(); }

void UnitOrders::chooseExit(int id) {
    const Unit* p = passenger(id);
    if (!p || !canCommand()) return;
    if (!canGetOff(*p)) {
        screen_.startMode<MoveMode>();
        refuse(p->movesLeft() <= 0 ? "The " + p->name() + " has no movement left this turn. It can get off next turn."
                                   : "The " + p->name() + " cannot get off here: there is no free land it can reach.");
        return;
    }
    screen_.startMode<UnloadMode>(id);
    snd_.play(Sfx::Select, 40.f);
    setStatus("Click a blue tile to send the " + p->name() + " there (" + std::to_string(p->movesLeft()) + " movement). U: the next one aboard. Esc: cancel.");
}

void UnitOrders::nextPassenger() {
    const Unit* su = selected();
    if (!su || !canCommand() || su->capacity() == 0) return;
    const auto& cargo = su->cargo();
    if (cargo.empty()) {
        refuse("Nobody is aboard.");
        return;
    }
    size_t at = cargo.size() - 1;  // the one before the first to try
    for (size_t i = 0; i < cargo.size(); ++i)
        if (cargo[i]->id() == screen_.mode().passengerToUnload()) at = i;
    for (size_t k = 1; k <= cargo.size(); ++k) {
        const Unit& c = *cargo[(at + k) % cargo.size()];
        if (!canGetOff(c)) continue;
        chooseExit(c.id());
        return;
    }
    chooseExit(cargo.front()->id());  // nobody can: says why
}

void UnitOrders::unload(int id, P tile) {
    if (!passenger(id) || !game().unload(screen_.selectedId(), id, tile)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    screen_.startMode<MoveMode>();
    screen_.playEvents();
    std::string report = "Off the plane.";
    if (const Unit* u = game().unit(id))
        report = "The " + u->name() + " is off, with " + std::to_string(u->movesLeft()) +
                 (u->isDone() && u->movesLeft() > 0 ? " movement left: too little for another step here." : " movement left.");
    // On to the next one aboard that can get off.
    if (const Unit* su = selected())
        for (const auto& c : su->cargo())
            if (canGetOff(*c)) {
                screen_.startMode<UnloadMode>(c->id());
                report += " Now the " + c->name() + ": click where it goes, or press Esc.";
                break;
            }
    setStatus(report);
}

// ---------------------------------------------------------------- mines

void UnitOrders::openMine() {
    const Unit* su = selected();
    if (!su || !canCommand()) return;
    if (!game().openMine(su->id())) {
        refuse(su->opensMines() ? "No closed mine here: drive the Bulldozer onto one, or beside it." : "Only a Bulldozer can open a mine.");
        return;
    }
    screen_.playEvents();
    screen_.deselect();
    setStatus("The mine is open. Station a Truck on it to bring in the money.");
}

}  // namespace im
