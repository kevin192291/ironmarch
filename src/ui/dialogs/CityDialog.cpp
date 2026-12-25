#include "ui/dialogs/CityDialog.hpp"

#include <algorithm>
#include <array>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitOrders.hpp"
#include "ui/UnitText.hpp"
#include "ui/dialogs/ResearchDialog.hpp"

namespace im {

using namespace screen;

int CityDialog::firstRecruit_ = 0;

void CityDialog::draw() {
    Game& g = game();
    City* c = g.city(city_);
    if (!c) return dismiss();
    rows_.clear();
    close_ = false;
    volleyLead_ = -1;
    mine_ = c->owner() == viewer();
    canOrder_ = mine_ && g.current == viewer() && humanTurn() && !screen_.busy();
    owner_ = c->owner() < 0 ? "Neutral" : g.player(c->owner()).empire;
    units_ = g.unitsAt(c->pos(), viewer());
    std::erase_if(units_, [&](int id) { return g.unit(id)->owner() != c->owner(); });  // enemy aircraft overhead are not in it
    inside_ = ui_.window(centered(620.f, 402.f), c->name() + "  -  " + c->sizeName() + (mine_ ? "" : "  (" + owner_ + ")"), &close_);

    // Left: the city and the units in it.
    drawSummary(*c, inside_.position.y + 4.f);
    const float listEnd = drawGarrison(inside_.position.y + 84.f);
    const float buttonsEnd = drawAttackTogether(listEnd);
    drawNotes(*c, buttonsEnd, buttonsEnd > listEnd);
    // Middle and right: what to spend money on.
    drawBuildings(*c);
    if (mine_) {
        drawRecruits(*c);
        drawBottomButtons();
    } else {
        drawHowToTake(*c);
    }
    if (closeButton(inside_) || enterPressed()) close_ = true;
    if (!close_) return;
    dismiss();
    if (volleyLead_ >= 0) {
        screen_.select(volleyLead_);
        screen_.orders().aim(true);
    }
}

void CityDialog::drawSummary(const City& c, float y) {
    const Game& g = game();
    const float x0 = inside_.position.x;
    const float y0 = inside_.position.y;
    const int ownerColor = c.owner() < 0 ? -1 : g.player(c.owner()).color;
    ui_.sunken({{x0 + 4.f, y0 + 4.f}, {72.f, 72.f}}, sf::Color(86, 140, 52));
    ui_.sprite(art_.atlas, art_.city(c.size(), ownerColor), {x0 + 8.f, y0 + 8.f}, 2.f);
    float ly = y;
    auto row = [&](Icon ic, const std::string& label, const std::string& val, sf::Color col = pal::Text) {
        ui_.sprite(art_.atlas, art_.icon(ic), {x0 + 82.f, ly});
        ui_.text(label, x0 + 100.f, ly + 1.f, 11);
        ui_.text(val, x0 + 194.f, ly + 1.f, 11, col, Align::Right, true);
        ly += 18.f;
    };
    row(Icon::Money, "Tax", "+" + std::to_string(c.tax()));
    row(Icon::Defense, "Defence", "+" + std::to_string(g.defensePct(c.pos())) + "%");
    row(Icon::Research, "Research", c.has(B_University) ? "+" + std::to_string(c.research()) : "-");
    row(Icon::Hospital, "Healing", std::to_string(c.healPerTurn()) + " HP");
}

float CityDialog::drawGarrison(float ly) {
    const Game& g = game();
    const float x0 = inside_.position.x;
    ui_.text("In the city (" + std::to_string(units_.size()) + (units_.size() == 1 ? " unit):" : " units):"), x0 + 6.f, ly, 11, pal::Text,
             Align::Left, true);
    ly += 14.f;
    // The units, in a list that scrolls when there are more than fit.
    constexpr int kListRows = 6;
    constexpr float kRowH = 17.f;
    const int total = static_cast<int>(units_.size());
    list_ = {{x0 + 4.f, ly}, {194.f, kListRows * kRowH + 4.f}};
    ui_.sunken(list_, sf::Color::White);
    const bool scrolls = total > kListRows;
    const float rowW = list_.size.x - (scrolls ? 17.f : 4.f);
    if (scrolls) {
        if (ui_.hover(list_) && input().wheel != 0.f) firstUnit_ += input().wheel > 0.f ? -1 : 1;
        ui_.scrollbar({{list_.position.x + list_.size.x - 15.f, list_.position.y + 2.f}, {13.f, list_.size.y - 4.f}}, total,
                      kListRows, firstUnit_);
    } else {
        firstUnit_ = 0;
    }
    if (units_.empty())
        ui_.text(mine_ ? "Nobody! An enemy could walk in." : "Empty: walk a unit in to take it.", x0 + 8.f, ly + 3.f, 11, mine_ ? pal::Bad : pal::Good);
    ly += 2.f;
    for (int k = firstUnit_; k < std::min(total, firstUnit_ + kListRows); ++k) {
        const Unit* iu = g.unit(units_[static_cast<size_t>(k)]);
        if (!iu) continue;
        const bool ready = mine_ && g.canAct(*iu) && canOrder_;
        const sf::FloatRect row{{x0 + 6.f, ly}, {rowW, kRowH}};
        rows_[iu->id()] = row;
        if (mine_ && ui_.hover(row)) {
            ui_.rect(row, ready ? sf::Color(214, 224, 255) : sf::Color(205, 205, 205));
            ui_.tooltip(ready ? "Click to give this unit orders." : "This unit has finished for this turn.");
        }
        const bool dim = mine_ && !ready;
        ui_.sprite(art_.atlas, art_.unit(iu->type(), g.player(iu->owner()).color), {x0 + 8.f, ly + 1.f}, 0.5f,
                   dim ? sf::Color(120, 120, 120) : sf::Color::White);
        const std::string load = mine_ && !iu->cargo().empty() ? ", " + std::to_string(iu->cargo().size()) + " aboard" : "";
        ui_.text(iu->name() + ", HP " + std::to_string(iu->hp()) + load + (dim ? " (done)" : ""), x0 + 28.f, ly + 2.f, 11,
                 dim ? pal::Grey : pal::Text);
        if (ready && ui_.clicked(row)) {
            close_ = true;
            screen_.select(iu->id());
            setStatus(iu->name() + " selected: click a blue tile to move out, or a red enemy to attack.");
        }
        ly += kRowH;
    }
    return list_.position.y + list_.size.y + 6.f;
}

float CityDialog::drawAttackTogether(float ly) {
    if (!canOrder_) return ly;
    const Game& g = game();
    const float x0 = inside_.position.x;
    std::vector<std::vector<int>> groups;
    std::array<bool, U_Count> seen{};
    for (int id : units_) {
        const Unit* iu = g.unit(id);
        if (!iu || iu->owner() != viewer() || seen[static_cast<size_t>(iu->type())]) continue;
        seen[static_cast<size_t>(iu->type())] = true;
        std::vector<int> sq = g.squad(*iu);
        if (sq.size() >= 2) groups.push_back(std::move(sq));
    }
    std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
    if (groups.size() > 2) groups.resize(2);
    for (const auto& sq : groups) {
        const Unit* lead = g.unit(sq.front());
        const int n = static_cast<int>(sq.size());
        const bool gun = lead->isGun();
        const bool any = !g.attackTargets(*lead).empty();
        const sf::FloatRect br{{x0 + 4.f, ly}, {194.f, 18.f}};
        if (ui_.button(br, "All " + std::to_string(n) + " " + plural(lead->type(), n) + (gun ? " fire" : " attack"), any)) {
            volleyLead_ = lead->id();
            close_ = true;
        }
        if (ui_.hover(br))
            ui_.tooltip(any ? "Attack together: aim all " + std::to_string(n) + " " + plural(lead->type(), n) +
                                  " at once.\nClick an enemy on the map and they " + (gun ? "fire" : "attack") +
                                  " until it is destroyed."
                            : "No enemy in range of the " + plural(lead->type(), n) + " here.");
        ly += 21.f;
    }
    return groups.empty() ? ly : ly + 2.f;
}

void CityDialog::drawNotes(const City& c, float ly, bool squads) {
    const Game& g = game();
    const float x0 = inside_.position.x;
    const bool held = g.groundUnitAt(c.pos()) != nullptr;
    if (mine_) {
        ui_.text("Treasury: " + std::to_string(me().money) + " credits", x0 + 6.f, ly, 11, pal::Text, Align::Left, true);
        ly += 14.f;
        ui_.text("Income: " + plus(g.income(viewer())) + " a turn", x0 + 6.f, ly, 11, pal::Grey);
        ly += 20.f;
    }
    float hy = ly;
    // (No room for the note under the attack-together buttons: the rows' tooltips say the same.)
    const std::string note = !mine_ ? "Cities pay tax every turn to whoever holds them."
                             : squads ? ""
                             : !held && !units_.empty()
                                 ? "Aircraft cannot hold a city: an enemy could walk in. Keep a ground unit here."
                                      : "Click a unit above to give it orders (scroll for more). The strongest one defends. Recruit as many as "
                                        "you can pay for: they can act at once. Vehicles and aircraft need a Factory.";
    for (const auto& line : ui_.wrap(note, 190.f, 10)) {
        ui_.text(line, x0 + 6.f, hy, 10, pal::Grey);
        hy += 12.f;
    }
}

void CityDialog::drawBuildings(City& c) {
    const Game& g = game();
    const float x0 = inside_.position.x;
    const float y0 = inside_.position.y;
    const float bx = x0 + 204.f;
    const float bw = 200.f;
    const sf::FloatRect bbox{{bx, y0 + 2.f}, {bw, inside_.size.y - 30.f}};
    ui_.groupBox(bbox, "Buildings");
    float by = y0 + 18.f;
    for (int b = 0; b < B_Count; ++b) {
        const Building& bi = buildingKind(b);
        const bool has = c.has(b);
        ui_.sprite(art_.atlas, art_.buildingIcon(b), {bx + 6.f, by});
        ui_.text(bi.name(), bx + 26.f, by, 12, has ? pal::Good : pal::Text, Align::Left, true);
        const sf::FloatRect br{{bx + bw - 70.f, by - 1.f}, {64.f, 17.f}};
        if (has) {
            ui_.text("Built", br.position.x + br.size.x / 2.f, by, 11, pal::Good, Align::Center, true);
        } else if (!mine_) {
            ui_.text("-", br.position.x + br.size.x / 2.f, by, 11, pal::Grey, Align::Center);
        } else {
            std::string why;
            const bool ok = g.canBuild(c, b, &why) && canOrder_;
            if (ui_.button(br, "Build " + std::to_string(bi.cost()), ok)) build(c, b);
            if (!ok && ui_.hover(br)) ui_.tooltip(why.empty() ? "Not now." : why);
        }
        float dy = by + 16.f;
        const std::string desc = has && b == B_University
                                     ? "Makes +" + std::to_string(c.research()) + " research points every turn (R: research)."
                                     : std::string(bi.description());
        for (const auto& line : ui_.wrap(desc, bw - 32.f, 10)) {
            ui_.text(line, bx + 26.f, dy, 10, pal::Grey);
            dy += 11.f;
        }
        by += 54.f;
    }
}

void CityDialog::build(City& c, int building) {
    const bool firstResearch = buildingKind(building).researchPerTurn(c) > 0 && game().researchPerTurn(viewer()) == 0;
    if (!game().build(c.id(), building)) return;
    screen_.playEvents();
    // Let the player choose what the new University works on, then come back to recruit it.
    if (firstResearch) screen_.openOver<ResearchDialog>();
}

void CityDialog::drawRecruits(City& c) {
    Game& g = game();
    const Player& pl = me();
    const float x0 = inside_.position.x;
    const float y0 = inside_.position.y;
    const float rx = x0 + 410.f;
    const float rw = inside_.size.x - 414.f;
    ui_.groupBox({{rx, y0 + 2.f}, {rw, inside_.size.y - 30.f}}, "Recruit (as many as you can pay)");
    float ry = y0 + 17.f;
    // More kinds than fit: the list scrolls.
    constexpr int kRecruitRows = 10;
    const float rlist = rw - 17.f;  // a row's width beside the scroll bar
    const sf::FloatRect recruitArea{{rx, ry}, {rw, kRecruitRows * 32.f}};
    if (ui_.hover(recruitArea) && input().wheel != 0.f) firstRecruit_ += input().wheel > 0.f ? -1 : 1;
    ui_.scrollbar({{rx + rw - 17.f, ry}, {13.f, recruitArea.size.y}}, U_Count, kRecruitRows, firstRecruit_);
    for (int t = firstRecruit_; t < std::min<int>(U_Count, firstRecruit_ + kRecruitRows); ++t) {
        const Unit& info = unitKind(t);
        const bool known = pl.knows(t);
        const sf::FloatRect rowR{{rx + 3.f, ry - 1.f}, {rlist - 6.f, 30.f}};
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {rx + 4.f, ry + 4.f}, 0.75f, known ? sf::Color::White : sf::Color(90, 90, 90));
        ui_.text(info.name(), rx + 30.f, ry, 11, known ? pal::Text : pal::Grey, Align::Left, true);
        std::string brief = "Atk " + (info.attack() > 0 ? std::to_string(info.attack()) : "-") + " Def " + std::to_string(info.defense()) + " Mv " + std::to_string(info.moves());
        if (info.isRanged()) brief += " R" + std::to_string(info.minRange()) + "-" + std::to_string(info.maxRange());
        ui_.text(known ? brief : "Needs research", rx + 30.f, ry + 13.f, 10, pal::Grey);
        std::string why;
        const bool ok = g.canRecruit(c, t, &why) && canOrder_;
        const sf::FloatRect br{{rx + rlist - 44.f, ry + 3.f}, {40.f, 18.f}};
        if (ui_.button(br, std::to_string(info.cost()), ok)) {
            if (g.recruit(c.id(), t)) {
                screen_.playEvents();
                setStatus(std::string("Recruited: ") + info.name() + ". " + std::to_string(pl.money) + " credits left.");
            }
        }
        if (ui_.hover(rowR))
            ui_.tooltip(std::string(info.name()) + " - " + std::to_string(info.cost()) + " credits\n" + info.description() + "\n" + unitLine(t) +
                        (ok ? "\nClick the price to recruit." : "\n" + why));
        ry += 32.f;
    }
}

void CityDialog::drawHowToTake(const City& c) {
    const float x0 = inside_.position.x;
    const float y0 = inside_.position.y;
    const float rx = x0 + 410.f;
    const float rw = inside_.size.x - 414.f;
    ui_.groupBox({{rx, y0 + 2.f}, {rw, inside_.size.y - 30.f}}, owner_);
    const std::string how =
        c.owner() < 0 ? "Nobody owns this city. Walk any of your units into it to claim it: +" + std::to_string(c.tax()) +
                           " credits a turn for you, and a safe place for your army."
                     : "This city belongs to the " + owner_ + ". Destroy the units units_, then walk one of yours in to capture it" +
                           " (+" + std::to_string(c.tax()) + " credits a turn).";
    float hy2 = y0 + 20.f;
    for (const auto& line : ui_.wrap(how, rw - 16.f, 11)) {
        ui_.text(line, rx + 8.f, hy2, 11);
        hy2 += 14.f;
    }
}

void CityDialog::drawBottomButtons() {
    const float x = inside_.position.x;
    const float y = inside_.position.y + inside_.size.y - 22.f;
    const bool more = game().countCities(viewer()) > 1;
    if (ui_.button({{x + 4.f, y}, {80.f, 20.f}}, "< Prev city", more)) showNeighbour(-1);
    if (ui_.button({{x + 88.f, y}, {80.f, 20.f}}, "Next city >", more)) showNeighbour(1);
}

void CityDialog::showNeighbour(int direction) {
    std::vector<int> cities;
    for (const City& c : game().cities)
        if (c.owner() == viewer()) cities.push_back(c.id());
    const auto here = std::find(cities.begin(), cities.end(), city_);
    if (here == cities.end()) return;
    const int n = static_cast<int>(cities.size());
    const int i = static_cast<int>(here - cities.begin()) + direction;
    city_ = cities[static_cast<size_t>((i + n) % n)];
    firstUnit_ = 0;
}

sf::Vector2f CityDialog::rowOf(int unit) const {
    const auto it = rows_.find(unit);
    return it == rows_.end() ? Dialog::rowOf(unit) : it->second.getCenter();
}

}  // namespace im
