#include "ui/dialogs/MineDialog.hpp"

#include <algorithm>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"

namespace im {

using namespace screen;

namespace {

std::string turns(int n) { return std::to_string(n) + (n == 1 ? " turn" : " turns"); }

}  // namespace

void MineDialog::draw() {
    const Mine& m = game().mines[static_cast<size_t>(mine_)];
    close_ = false;
    rows_.clear();
    inside_ = ui_.window(centered(430.f, 262.f), m.name(), &close_);
    drawSummary(m);
    drawUnits(m);
    drawFactory(m);
    drawBottomButtons();
    if (closeButton(inside_) || enterPressed()) close_ = true;
    if (close_) dismiss();
}

void MineDialog::drawSummary(const Mine& m) {
    const sf::Vector2f p = inside_.position;
    const float right = p.x + inside_.size.x - 10.f;
    ui_.sunken({{p.x + 4.f, p.y + 4.f}, {72.f, 72.f}}, sf::Color(86, 140, 52));
    ui_.sprite(art_.atlas, art_.mine(m.kind, m.open), {p.x + 8.f, p.y + 8.f}, 2.f);
    if (m.factory) ui_.sprite(art_.atlas, art_.icon(Icon::Factory), {p.x + 56.f, p.y + 8.f});
    float y = p.y + 6.f;
    const auto row = [&](const std::string& label, const std::string& value, sf::Color color = pal::Text) {
        ui_.text(label, p.x + 86.f, y, 12);
        ui_.text(value, right, y, 12, color, Align::Right, true);
        y += 18.f;
    };
    const Unit* truck = game().truckAt(m);
    if (!m.open) row("State", "Closed: a Bulldozer has to open it", pal::Bad);
    else if (!truck) row("State", "Open, but no Truck is working it", pal::Bad);
    else row("State", truck->owner() == viewer() ? "Working for you" : "Working for the " + game().player(truck->owner()).empire, truck->owner() == viewer() ? pal::Good : pal::Bad);
    row("Makes", "+" + std::to_string(m.yield()) + " credits a turn");
    row("Waiting for a Truck", std::to_string(m.stock) + " credits");
    ui_.text("Without a Truck, up to " + turns(kMineStockTurns) + " of credits pile up here.", p.x + 86.f, y, 10, pal::Grey);
}

void MineDialog::drawUnits(const Mine& m) {
    const Game& g = game();
    const sf::FloatRect box{{inside_.position.x + 4.f, inside_.position.y + 82.f}, {inside_.size.x - 8.f, 62.f}};
    ui_.groupBox(box, "At the mine");
    const float x = box.position.x + 8.f;
    float y = box.position.y + 15.f;
    const std::vector<int> here = g.unitsAt(m.pos, viewer());
    if (here.empty()) {
        ui_.text(m.open ? "Nobody. Drive a Truck here to bring in the credits." : "Nobody. Drive a Bulldozer here and press B to open the mine.", x, y + 4.f, 12, pal::Grey);
        return;
    }
    // One unit on the ground, and perhaps an aircraft over it.
    for (size_t i = 0; i < here.size() && i < 2; ++i) {
        const Unit& u = *g.unit(here[i]);
        const bool mine = u.owner() == viewer();
        const bool ready = mine && g.current == viewer() && humanTurn() && !screen_.busy() && g.canAct(u);
        const sf::FloatRect row{{x - 3.f, y}, {box.size.x - 10.f, 20.f}};
        rows_[u.id()] = row;
        if (mine && ui_.hover(row)) {
            ui_.rect(row, ready ? sf::Color(214, 224, 255) : sf::Color(205, 205, 205));
            ui_.tooltip(ready ? "Click to give this unit orders." : "This unit has finished for this turn.");
        }
        ui_.sprite(art_.atlas, art_.unit(u.type(), g.player(u.owner()).color), {x, y + 2.f}, 0.5f);
        ui_.text(g.player(u.owner()).adjective() + " " + u.name() + ", HP " + std::to_string(u.hp()) + "/10", x + 22.f, y + 3.f, 12);
        if (g.workedMine(u)) ui_.text("bringing in the credits", row.position.x + row.size.x - 6.f, y + 4.f, 11, pal::Good, Align::Right);
        if (ready && ui_.clicked(row)) {
            close_ = true;
            screen_.select(u.id());
            setStatus(u.name() + " selected: click a blue tile to move it.");
        }
        y += 21.f;
    }
}

void MineDialog::drawFactory(const Mine& m) {
    const sf::FloatRect box{{inside_.position.x + 4.f, inside_.position.y + 148.f}, {inside_.size.x - 8.f, 60.f}};
    ui_.groupBox(box, "Improvement");
    const float x = box.position.x + 8.f;
    const float y = box.position.y + 16.f;
    ui_.sprite(art_.atlas, art_.icon(Icon::Factory), {x, y});
    ui_.text("Factory", x + 22.f, y, 12, m.factory ? pal::Good : pal::Text, Align::Left, true);
    const std::string more = "+" + std::to_string(kMineFactoryPct) + "% output";
    ui_.text(m.factory ? more + " for whoever works this mine."
                       : more + ": " + std::to_string(m.yield()) + " becomes " + std::to_string(m.yieldWithFactory()) + " credits a turn. Optional.",
             x + 22.f, y + 17.f, 11, pal::Grey);
    const sf::FloatRect button{{box.position.x + box.size.x - 86.f, y - 1.f}, {78.f, 18.f}};
    if (m.factory) {
        ui_.text("Built", button.getCenter().x, y, 11, pal::Good, Align::Center, true);
        return;
    }
    std::string why;
    const bool ok = game().canBuildMineFactory(mine_, &why) && humanTurn() && game().current == viewer() && !screen_.busy();
    if (ui_.button(button, "Build " + std::to_string(kMineFactoryCost), ok) && game().buildMineFactory(mine_)) screen_.playEvents();
    if (!ok && ui_.hover(button)) ui_.tooltip(why.empty() ? "Not now." : why);
}

void MineDialog::drawBottomButtons() {
    const float x = inside_.position.x;
    const float y = inside_.position.y + inside_.size.y - 22.f;
    const std::vector<int> mines = workedMines();
    const bool more = mines.size() > 1 || (mines.size() == 1 && mines.front() != mine_);
    if (ui_.button({{x + 4.f, y}, {84.f, 20.f}}, "< Prev mine", more)) showNeighbour(-1);
    if (ui_.button({{x + 92.f, y}, {84.f, 20.f}}, "Next mine >", more)) showNeighbour(1);
}

std::vector<int> MineDialog::workedMines() const {
    std::vector<int> mines;
    for (const Unit* u : game().units.ownedBy(viewer()))
        if (game().workedMine(*u)) mines.push_back(game().map.at(u->pos()).mine);
    std::sort(mines.begin(), mines.end());
    return mines;
}

void MineDialog::showNeighbour(int direction) {
    const std::vector<int> mines = workedMines();
    if (mines.empty()) return;
    const auto next = direction > 0 ? std::upper_bound(mines.begin(), mines.end(), mine_) : std::lower_bound(mines.begin(), mines.end(), mine_);
    if (direction > 0) mine_ = next == mines.end() ? mines.front() : *next;
    else mine_ = next == mines.begin() ? mines.back() : *(next - 1);
}

sf::Vector2f MineDialog::rowOf(int unit) const {
    const auto it = rows_.find(unit);
    return it == rows_.end() ? Dialog::rowOf(unit) : it->second.getCenter();
}

}  // namespace im
