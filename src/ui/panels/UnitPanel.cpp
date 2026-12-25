#include "ui/panels/UnitPanel.hpp"

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitOrders.hpp"
#include "ui/UnitText.hpp"
#include "ui/modes/MapMode.hpp"

namespace im {

using namespace screen;

float UnitPanel::draw(float x, float y, float w) {
    const Unit* su = selected();
    Extras extras{};
    if (su) {
        extras.carrier = su->capacity() > 0;
        extras.minesOpener = su->opensMines();
        extras.canBoard = game().transportFor(*su) != nullptr;
        extras.squad = !extras.carrier && game().squad(*su).size() >= 2;
    }
    const float h = 134.f + extras.height();
    ui_.groupBox({{x, y}, {w, h}}, "Selected unit");
    if (!su) {
        drawWithoutUnit(x, y, w, h);
        return h;
    }
    const int id = su->id();
    drawFacts(*su, x, y, w);
    drawButtons(*su, extras, x, y + 90.f, w);
    const float bw = (w - 16.f) / 2.f;
    const float by = y + h - 22.f;
    if (ui_.button({{x + 6.f, by}, {bw, 17.f}}, "Done (Space)", canCommand()) && screen_.selectedId() == id) screen_.orders().finish();
    if (ui_.button({{x + 10.f + bw, by}, {bw, 17.f}}, "Next (N)", canCommand())) screen_.selectNext();
    return h;
}

void UnitPanel::drawFacts(const Unit& unit, float x, float y, float w) {
    ui_.sunken({{x + 6.f, y + 16.f}, {38.f, 38.f}}, sf::Color(86, 140, 52));
    ui_.sprite(art_.atlas, art_.unit(unit.type(), me().color), {x + 9.f, y + 19.f});
    ui_.text(unit.name(), x + 50.f, y + 13.f, 12, pal::Text, Align::Left, true);
    ui_.text("HP " + std::to_string(unit.hp()) + "/10", x + 50.f, y + 28.f, 11);
    ui_.progress({{x + 100.f, y + 31.f}, {w - 106.f, 8.f}}, static_cast<float>(unit.hp()) / kMaxHp,
                 unit.hp() > 6 ? sf::Color(40, 180, 40) : (unit.hp() > 3 ? sf::Color(220, 180, 20) : sf::Color(210, 40, 30)));
    ui_.text("Attack " + attackText(unit) + "   Defence " + std::to_string(unit.defense()), x + 50.f, y + 42.f, 11);
    std::string mv = "Move " + std::to_string(unit.movesLeft()) + "/" + std::to_string(unit.moves()) + " (" + moveClassName(unit.moveClass()) + ")";
    if (unit.isRanged()) mv += "  Range " + std::to_string(unit.minRange()) + "-" + std::to_string(unit.maxRange());
    ui_.text(mv, x + 8.f, y + 58.f, 11);
    ui_.text(stateOf(unit), x + 8.f, y + 72.f, 11, unit.hasMoved() ? pal::Grey : pal::Good);
}

std::string UnitPanel::stateOf(const Unit& unit) const {
    const bool carrier = unit.capacity() > 0;
    if (const Mine* m = game().workedMine(unit)) return "Working the mine: +" + std::to_string(m->yield()) + " a turn.";
    if (!unit.hasMoved()) {
        if (carrier) return "Ready: can fly, load and unload.";
        if (unit.attack() <= 0) return "Ready: can move.";
        return unit.isGun() ? "Ready: move or fire, not both." : "Ready: can move and attack.";
    }
    if (!game().canAct(unit)) return "Finished for this turn.";
    if (unit.movesLeft() > 0) return "Can still move " + std::to_string(unit.movesLeft()) + (carrier ? ", load and unload." : ".");
    return carrier ? "Moved: can still load or unload." : "Moved: can still attack.";
}

void UnitPanel::drawButtons(const Unit& unit, const Extras& extras, float x, float y, float w) {
    UnitOrders& orders = screen_.orders();
    const MapMode& mode = screen_.mode();
    const float half = (w - 16.f) / 2.f;
    const bool ok = canCommand();
    const bool gun = unit.isGun();
    const bool canAim = ok && game().canAct(unit) && !(gun && unit.hasMoved()) && unit.attack() > 0;
    if (ui_.button({{x + 6.f, y}, {half, 19.f}}, "Move", ok, !mode.isAiming() && mode.passengerToUnload() < 0)) screen_.mode().cancel();
    const sf::FloatRect attack{{x + 10.f + half, y}, {half, 19.f}};
    if (ui_.button(attack, "Attack (F)", canAim, mode.isAiming() && !mode.isAimingTogether())) orders.toggleAim(false);
    if (ui_.hover(attack))
        ui_.tooltip(unit.attack() <= 0         ? "The " + unit.name() + " is unarmed."
                    : gun && unit.hasMoved() ? "Guns cannot fire after moving."
                                             : "Aim: shows how far this unit can hit, and marks the enemies in reach with a crosshair.");
    y += 22.f;
    // The orders below may take the unit off the map, so nothing after them may use it.
    if (extras.carrier) {
        drawCargo(unit, x, y, w);
        y += 40.f;
    }
    const auto wide = [&] { return sf::FloatRect{{x + 6.f, y}, {w - 12.f, 19.f}}; };
    if (extras.minesOpener) {
        if (ui_.hover(wide())) ui_.tooltip("Opens the mine this Bulldozer is on or beside. It then makes credits every turn,\nand a Truck stationed on it brings them in.");
        if (ui_.button(wide(), "Open the mine (B)", ok && game().openableMine(unit) >= 0)) return orders.openMine();
        y += 22.f;
    }
    if (extras.canBoard) {
        if (ui_.button(wide(), "Board the " + game().transportFor(unit)->name() + " (L)", ok)) return orders.load();
        y += 22.f;
    }
    if (extras.squad) {
        // Several of this kind in the city: one order for all of them.
        const int n = static_cast<int>(game().squad(unit).size());
        const std::string all = std::to_string(n);
        if (ui_.button(wide(), "All " + all + (gun ? " fire together (G)" : " attack together (G)"), canAim, mode.isAimingTogether())) orders.toggleAim(true);
        if (ui_.hover(wide()))
            ui_.tooltip("Attack together: all " + all + " ready " + plural(unit.type(), n) + " in this city aim as one.\nClick an enemy: they " +
                        (gun ? "fire" : "attack") + " one after another until it is destroyed,\nand the rest stay ready for the next target." +
                        (gun ? "" : "\nUnits not next to the enemy step out of the city to attack."));
    }
}

void UnitPanel::drawCargo(const Unit& transport, float x, float y, float w) {
    UnitOrders& orders = screen_.orders();
    const bool ok = canCommand();
    const float half = (w - 16.f) / 2.f;
    if (ui_.button({{x + 6.f, y}, {half, 17.f}}, "Load (L)", ok && !game().boardable(transport).empty())) orders.load();
    if (ui_.button({{x + 10.f + half, y}, {half, 17.f}}, "Unload (U)", ok && game().canUnload(transport), screen_.mode().passengerToUnload() >= 0))
        orders.nextPassenger();
    y += 19.f;
    for (int seat = 0; seat < transport.capacity(); ++seat) {
        // One box per seat; click a passenger to choose where it goes.
        const sf::FloatRect cell{{x + 6.f + 38.f * static_cast<float>(seat), y}, {36.f, 18.f}};
        const Unit* aboard = seat < static_cast<int>(transport.cargo().size()) ? transport.cargo()[static_cast<size_t>(seat)].get() : nullptr;
        const bool chosen = aboard && aboard->id() == screen_.mode().passengerToUnload();
        ui_.sunken(cell, chosen ? sf::Color(150, 200, 255) : sf::Color(214, 214, 214));
        if (!aboard) continue;
        ui_.sprite(art_.atlas, art_.unit(aboard->type(), me().color), {cell.position.x + 2.f, y + 1.f}, 0.5f);
        ui_.text(std::to_string(aboard->hp()), cell.position.x + 20.f, y + 3.f, 10, aboard->isHurt() ? pal::Bad : pal::Text);
        if (ui_.hover(cell))
            ui_.tooltip(aboard->name() + ", HP " + std::to_string(aboard->hp()) + "/10, movement " + std::to_string(aboard->movesLeft()) + "/" +
                        std::to_string(aboard->moves()) + "\nClick it, then click where it goes.");
        if (!ok || !ui_.clicked(cell)) continue;
        if (chosen) screen_.mode().cancel();
        else orders.chooseExit(aboard->id());
    }
}

void UnitPanel::drawWithoutUnit(float x, float y, float w, float h) {
    const Game& g = game();
    float ty = y + 15.f;
    const int ready = g.readyUnits(viewer());
    std::string msg = "Please wait while the other empires move.";
    if (g.placing)
        msg = "Choose where your capital stands. Move the mouse over the map: a green B marks a place you can build on. Click it to found your base.";
    else if (humanTurn() && ready > 0)
        msg = "Click one of your units on the map. Units in a city: click the city, then the unit. " + std::to_string(ready) +
              (ready == 1 ? " unit" : " units") + " can still act.";
    else if (humanTurn())
        msg = "All your units have acted. End the turn when you are ready.";
    for (const auto& line : ui_.wrap(msg, w - 14.f, 11)) {
        ui_.text(line, x + 7.f, ty, 11, pal::Grey);
        ty += 13.f;
    }
    if (ui_.button({{x + 6.f, y + h - 22.f}, {w - 12.f, 17.f}}, "Select next unit (N)", canCommand() && ready > 0)) screen_.selectNext();
}

}  // namespace im
