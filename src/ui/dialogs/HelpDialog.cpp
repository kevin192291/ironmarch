#include "ui/dialogs/HelpDialog.hpp"

#include <algorithm>
#include <vector>

namespace im {

namespace {

const char* const kHelp =
    "GOAL: Take over the land. Each empire starts with a capital and three units. Every other city is neutral. "
    "An empire that loses all its cities is out. The last empire standing wins. If there is a turn limit, the "
    "highest score wins when it runs out.\n"
    "\n"
    "MOVING: Click one of your units (for units inside a city, click the city, then the unit in the city window). "
    "Blue tiles show where it can go this turn and red tiles show enemies it can "
    "attack. Click a blue tile and the unit walks there. Click a red enemy and it moves next to it and attacks; "
    "point at the enemy first to see the damage. Right-click or Esc cancels. A unit can move in as many steps as "
    "you like until its movement points are used up, and attacks once per turn, which ends its turn. Roads and bridges cost ground units 1 point a tile, "
    "plains 2, sand, snow and forest more, hills and swamp the most; wheels suffer most off the road. Aircraft pay 1 everywhere. Grey units have finished.\n"
    "\n"
    "CITIES: Walk any unit into a neutral city to claim it. You can capture an enemy city once nobody is standing "
    "in it. Cities pay tax every turn and protect the units inside (+40% defence). Your city can hold any number of units: when "
    "it is attacked, the unit best able to resist defends. Click your city to build a Factory "
    "(vehicles and aircraft), a Bank (+50% tax), a University (research points), a Bunker (+40% defence), a Hospital (faster "
    "healing) or a Radar. Recruit as many units as you can pay for: they appear inside the city "
    "and can act at once.\n"
    "\n"
    "MINES: Gold mines (+20 a turn), coal mines (+14) and wood mills (+10) make money. Drive a Bulldozer onto one, or beside it, "
    "and press B to open it. Then station a Truck on it: it brings in the money every turn while it stays. An open mine without a Truck "
    "stores up to 10 turns of money. Mines belong to nobody: if the enemy destroys your Truck, they can put theirs there. Click a mine to look at it: with your Truck there you can add a factory (50 credits) for 20% more.\n"
    "\n"
    "ATTACKING: Press F (or click Attack) to aim the selected unit. The shaded area is everywhere it can hit this "
    "turn, and enemies in reach get a crosshair. Click one to fire. Artillery hits targets 2 to 6 tiles away, "
    "Rocket Launchers 3 to 8. Esc or right-click goes back to moving.\n"
    "\n"
    "ATTACK TOGETHER: Several units of one kind in a city can take one order. Select one and press G (or click "
    "'All N fire together'), or use the 'All N ...' button in the city window, then click an enemy. They fire one "
    "after another until it is destroyed; the rest stay ready and aim at the next target.\n"
    "\n"
    "COMBAT: The attacker strikes first. If the defender survives and is next to the attacker, it strikes back "
    "with what it has left. Forests, hills, mountains and cities protect the defender. Artillery and rockets fire "
    "from a distance and nobody can strike back at them, but they cannot move and fire in the same turn. Units "
    "heal inside your cities.\n"
    "\n"
    "AIRCRAFT: They fly over any terrain and past any enemy. Only an AA Tank can hit them (up to 3 tiles away). They "
    "cannot claim or hold a city. A Stealth Bomber is invisible to enemies except within 8 tiles of a city of theirs with a "
    "Radar. The C-5 Galaxy carries 5 ground units: L loads the units beside it or in its city, as often as you like. U (or a click on a passenger) picks who gets off: click a blue tile and it walks there from the plane, with the movement it has left.\n"
    "\n"
    "MAP: The mouse wheel or + and - zoom, drag the map with the mouse or scroll with WASD or the arrow keys (Shift: faster), 0 shows the whole map.\n"
    "\n"
    "KEYS: F attack mode, G attack together, N next unit, Space finish unit, L load, U unload, B open a mine, C manage city or mine, R research, Enter end turn, F5 save, F9 load, M sound, "
    "F10 UI size, F11 fullscreen, Esc menu. Hold Space to speed up the enemy turns.";

}  // namespace

void HelpDialog::draw() {
    bool close = false;
    // As wide as the screen allows; the text gets smaller if it still does not fit.
    const float ww = std::min(720.f, ui_.size().x - 16.f);
    const float wh = std::min(470.f, ui_.size().y - 16.f);
    unsigned size = 12;
    float lh = 15.f;
    std::vector<std::string> lines = ui_.wrap(kHelp, ww - 16.f, size);
    while (size > 9 && static_cast<float>(lines.size()) * lh > wh - 56.f) {
        --size;
        lh -= 1.3f;
        lines = ui_.wrap(kHelp, ww - 16.f, size);
    }
    const sf::FloatRect cr = ui_.window(centered(ww, std::min(wh, static_cast<float>(lines.size()) * lh + 56.f)), "How to play", &close);
    float y = cr.position.y + 4.f;
    for (const auto& line : lines) {
        ui_.text(line, cr.position.x + 8.f, y, size);
        y += lh;
    }
    if (closeButton(cr)) close = true;
    if (close) dismiss();
}

}  // namespace im
