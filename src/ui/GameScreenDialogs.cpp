// GameScreen: the windows (city, research, menu, help, hand-over, game over).

#include "ui/GameScreen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>

#include "ai/ComputerPlayer.hpp"
#include "save/HallOfFame.hpp"
#include "save/Paths.hpp"
#include "save/Save.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"

namespace im {

using namespace screen;

// ---------------------------------------------------------------- dialogs

void GameScreen::drawDialog() {
    const bool fresh = dlg_ != dlgAtStart_;
    // A window opened by this frame's click must not also take that click: a button under the
    // cursor would fire at once.
    const auto pressed = in_->pressed;
    const auto released = in_->released;
    if (fresh) {
        in_->pressed = {};
        in_->released = {};
    }
    switch (dlg_) {
        case Dlg::City: dlgCity(); break;
        case Dlg::Research: dlgResearch(); break;
        case Dlg::Menu: dlgMenu(); break;
        case Dlg::Help: dlgHelp(); break;
        case Dlg::Handover: dlgHandover(); break;
        case Dlg::GameOver: dlgGameOver(); break;
        case Dlg::ConfirmEnd: dlgConfirmEnd(); break;
        default: break;
    }
    if (!fresh && dlg_ == dlgAtStart_ && dlg_ != Dlg::None && dlg_ != Dlg::Handover && dlg_ != Dlg::GameOver && in_->hit(K::Escape))
        closeDialog();
    if (fresh) {
        in_->pressed = pressed;
        in_->released = released;
    }
}

void GameScreen::dlgCity() {
    Game& g = *g_;
    City* c = g.city(dlgCity_);
    if (!c) {
        closeDialog();
        return;
    }
    cityRows_.clear();
    const bool mine = c->owner() == viewer_;  // other cities are shown read-only
    const bool myMove = mine && g.current == viewer_ && humanTurn() && anims_.empty();
    bool close = false;
    const std::string ownerName = c->owner() < 0 ? "Neutral" : g.players[static_cast<size_t>(c->owner())].empire;
    const sf::FloatRect cr = ui_.window(centered(620.f, 338.f),
                                        c->name() + "  -  " + c->sizeName() + (mine ? "" : "  (" + ownerName + ")"), &close);
    const float x0 = cr.position.x;
    const float y0 = cr.position.y;
    const Player& pl = me();
    const int ownerColor = c->owner() < 0 ? -1 : g.players[static_cast<size_t>(c->owner())].color;

    // Left: the city and what it gives you.
    ui_.sunken({{x0 + 4.f, y0 + 4.f}, {72.f, 72.f}}, sf::Color(86, 140, 52));
    ui_.sprite(art_.atlas, art_.city(c->size(), ownerColor), {x0 + 8.f, y0 + 8.f}, 2.f);
    float ly = y0 + 4.f;
    auto row = [&](Icon ic, const std::string& label, const std::string& val, sf::Color col = pal::Text) {
        ui_.sprite(art_.atlas, art_.icon(ic), {x0 + 82.f, ly});
        ui_.text(label, x0 + 100.f, ly + 1.f, 11);
        ui_.text(val, x0 + 194.f, ly + 1.f, 11, col, Align::Right, true);
        ly += 18.f;
    };
    row(Icon::Money, "Tax", "+" + std::to_string(c->tax()));
    row(Icon::Defense, "Defence", "+" + std::to_string(g.defensePct(c->pos())) + "%");
    row(Icon::Research, "Research", c->has(B_University) ? "+" + std::to_string(c->research()) : "-");
    row(Icon::Hospital, "Healing", std::to_string(c->healPerTurn()) + " HP");
    ly = y0 + 84.f;
    const std::vector<int> inside = g.unitsAt(c->pos());
    ui_.text("In the city (" + std::to_string(inside.size()) + (inside.size() == 1 ? " unit):" : " units):"), x0 + 6.f, ly, 11, pal::Text,
             Align::Left, true);
    ly += 14.f;
    // The units inside, in a list that scrolls when there are more than fit.
    constexpr int kListRows = 6;
    constexpr float kRowH = 17.f;
    const int total = static_cast<int>(inside.size());
    if (cityScrollFor_ != c->id()) {
        cityScrollFor_ = c->id();
        cityScroll_ = 0;
    }
    cityList_ = {{x0 + 4.f, ly}, {194.f, kListRows * kRowH + 4.f}};
    ui_.sunken(cityList_, sf::Color::White);
    const bool scrolls = total > kListRows;
    const float rowW = cityList_.size.x - (scrolls ? 17.f : 4.f);
    if (scrolls) {
        if (ui_.hover(cityList_) && in_->wheel != 0.f) cityScroll_ += in_->wheel > 0.f ? -1 : 1;
        ui_.scrollbar({{cityList_.position.x + cityList_.size.x - 15.f, cityList_.position.y + 2.f}, {13.f, cityList_.size.y - 4.f}}, total,
                      kListRows, cityScroll_);
    } else {
        cityScroll_ = 0;
    }
    if (inside.empty())
        ui_.text(mine ? "Nobody! An enemy could walk in." : "Empty: walk a unit in to take it.", x0 + 8.f, ly + 3.f, 11, mine ? pal::Bad : pal::Good);
    ly += 2.f;
    for (int k = cityScroll_; k < std::min(total, cityScroll_ + kListRows); ++k) {
        const Unit* iu = g.unit(inside[static_cast<size_t>(k)]);
        if (!iu) continue;
        const bool ready = mine && g.canAct(*iu) && myMove;
        const sf::FloatRect row{{x0 + 6.f, ly}, {rowW, kRowH}};
        cityRows_[iu->id()] = row;
        if (mine && ui_.hover(row)) {
            ui_.rect(row, ready ? sf::Color(214, 224, 255) : sf::Color(205, 205, 205));
            ui_.tooltip(ready ? "Click to give this unit orders." : "This unit has finished for this turn.");
        }
        const bool dim = mine && !ready;
        ui_.sprite(art_.atlas, art_.unit(iu->type(), g.players[static_cast<size_t>(iu->owner())].color), {x0 + 8.f, ly + 1.f}, 0.5f,
                   dim ? sf::Color(120, 120, 120) : sf::Color::White);
        ui_.text(std::string(unitKind(iu->type()).name()) + ", HP " + std::to_string(iu->hp()) + (dim ? " (done)" : ""), x0 + 28.f, ly + 2.f, 11,
                 dim ? pal::Grey : pal::Text);
        if (ready && ui_.clicked(row)) {
            close = true;
            select(iu->id());
            setStatus(std::string(unitKind(iu->type()).name()) + " selected: click a blue tile to move out, or a red enemy to attack.");
        }
        ly += kRowH;
    }
    ly = cityList_.position.y + cityList_.size.y + 6.f;
    // Attack together: one button for each kind with two or more ready units here.
    int volleyLead = -1;
    bool squads = false;
    if (mine && myMove) {
        std::vector<std::vector<int>> groups;
        std::array<bool, U_Count> seen{};
        for (int id : inside) {
            const Unit* iu = g.unit(id);
            if (!iu || iu->owner() != viewer_ || seen[static_cast<size_t>(iu->type())]) continue;
            seen[static_cast<size_t>(iu->type())] = true;
            std::vector<int> sq = g.squad(*iu);
            if (sq.size() >= 2) groups.push_back(std::move(sq));
        }
        std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
        if (groups.size() > 2) groups.resize(2);
        for (const auto& sq : groups) {
            const Unit* lead = g.unit(sq.front());
            const int n = static_cast<int>(sq.size());
            const bool gun = lead->isRanged();
            const bool any = !g.attackTargets(*lead).empty();
            const sf::FloatRect br{{x0 + 4.f, ly}, {194.f, 18.f}};
            if (ui_.button(br, "All " + std::to_string(n) + " " + plural(lead->type(), n) + (gun ? " fire" : " attack"), any)) {
                volleyLead = lead->id();
                close = true;
            }
            if (ui_.hover(br))
                ui_.tooltip(any ? "Attack together: aim all " + std::to_string(n) + " " + plural(lead->type(), n) +
                                      " at once.\nClick an enemy on the map and they " + (gun ? "fire" : "attack") +
                                      " until it is destroyed."
                                : "No enemy in range of the " + plural(lead->type(), n) + " here.");
            ly += 21.f;
            squads = true;
        }
        if (squads) ly += 2.f;
    }
    if (mine) {
        ui_.text("Treasury: " + std::to_string(pl.money) + " credits", x0 + 6.f, ly, 11, pal::Text, Align::Left, true);
        ly += 14.f;
        ui_.text("Income: " + plus(g.income(viewer_)) + " a turn", x0 + 6.f, ly, 11, pal::Grey);
        ly += 20.f;
    }
    float hy = ly;
    // (No room for the note under the attack-together buttons: the rows' tooltips say the same.)
    const std::string note = !mine ? "Cities pay tax every turn to whoever holds them."
                             : squads ? ""
                                      : "Click a unit above to give it orders (scroll for more). The strongest one defends. Recruit as many as "
                                        "you can pay for: they can act at once. Vehicles need a Factory.";
    for (const auto& line : ui_.wrap(note, 190.f, 10)) {
        ui_.text(line, x0 + 6.f, hy, 10, pal::Grey);
        hy += 12.f;
    }

    // Middle: buildings.
    const float bx = x0 + 204.f;
    const float bw = 200.f;
    const sf::FloatRect bbox{{bx, y0 + 2.f}, {bw, cr.size.y - 30.f}};
    ui_.groupBox(bbox, "Buildings");
    float by = y0 + 18.f;
    for (int b = 0; b < B_Count; ++b) {
        const Building& bi = buildingKind(b);
        const bool has = c->has(b);
        ui_.sprite(art_.atlas, art_.buildingIcon(b), {bx + 6.f, by});
        ui_.text(bi.name(), bx + 26.f, by, 12, has ? pal::Good : pal::Text, Align::Left, true);
        const sf::FloatRect br{{bx + bw - 70.f, by - 1.f}, {64.f, 17.f}};
        if (has) {
            ui_.text("Built", br.position.x + br.size.x / 2.f, by, 11, pal::Good, Align::Center, true);
        } else if (!mine) {
            ui_.text("-", br.position.x + br.size.x / 2.f, by, 11, pal::Grey, Align::Center);
        } else {
            std::string why;
            const bool ok = g.canBuild(*c, b, &why) && myMove;
            if (ui_.button(br, "Build " + std::to_string(bi.cost()), ok)) {
                const bool firstUniversity = b == B_University && g.researchPerTurn(viewer_) == 0;
                if (g.build(c->id(), b)) {
                    drainEvents();
                    if (firstUniversity) {
                        // Let the player choose what the new University works on.
                        dlg_ = Dlg::Research;
                        researchIntro_ = true;
                    }
                }
            }
            if (!ok && ui_.hover(br)) ui_.tooltip(why.empty() ? "Not now." : why);
        }
        float dy = by + 16.f;
        const std::string desc = has && b == B_University
                                     ? "Makes +" + std::to_string(c->research()) + " research points every turn (R: research)."
                                     : std::string(bi.description());
        for (const auto& line : ui_.wrap(desc, bw - 32.f, 10)) {
            ui_.text(line, bx + 26.f, dy, 10, pal::Grey);
            dy += 11.f;
        }
        by += 55.f;
    }

    // Right: recruit (your cities), or how to take it (other cities).
    const float rx = x0 + 410.f;
    const float rw = cr.size.x - 414.f;
    if (!mine) {
        ui_.groupBox({{rx, y0 + 2.f}, {rw, cr.size.y - 30.f}}, ownerName);
        const std::string how =
            c->owner() < 0 ? "Nobody owns this city. Walk any of your units into it to claim it: +" + std::to_string(c->tax()) +
                               " credits a turn for you, and a safe place for your army."
                         : "This city belongs to the " + ownerName + ". Destroy the units inside, then walk one of yours in to capture it" +
                               " (+" + std::to_string(c->tax()) + " credits a turn).";
        float hy2 = y0 + 20.f;
        for (const auto& line : ui_.wrap(how, rw - 16.f, 11)) {
            ui_.text(line, rx + 8.f, hy2, 11);
            hy2 += 14.f;
        }
        if (ui_.button({{cr.position.x + cr.size.x - 84.f, cr.position.y + cr.size.y - 22.f}, {80.f, 20.f}}, "Close") ||
            (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
            close = true;
        if (close) closeDialog();
        return;
    }
    ui_.groupBox({{rx, y0 + 2.f}, {rw, cr.size.y - 30.f}}, "Recruit (as many as you can pay for)");
    float ry = y0 + 17.f;
    for (int t = 0; t < U_Count; ++t) {
        const Unit& info = unitKind(t);
        const bool known = pl.unlocked[static_cast<size_t>(t)];
        const sf::FloatRect rowR{{rx + 3.f, ry - 1.f}, {rw - 6.f, 30.f}};
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {rx + 4.f, ry + 4.f}, 0.75f, known ? sf::Color::White : sf::Color(90, 90, 90));
        ui_.text(info.name(), rx + 30.f, ry, 11, known ? pal::Text : pal::Grey, Align::Left, true);
        std::string brief = "Atk " + std::to_string(info.attack()) + " Def " + std::to_string(info.defense()) + " Mv " + std::to_string(info.moves());
        if (info.maxRange() > 1) brief += " R" + std::to_string(info.minRange()) + "-" + std::to_string(info.maxRange());
        ui_.text(known ? brief : "Needs research", rx + 30.f, ry + 13.f, 10, pal::Grey);
        std::string why;
        const bool ok = g.canRecruit(*c, t, &why) && myMove;
        const sf::FloatRect br{{rx + rw - 48.f, ry + 3.f}, {42.f, 18.f}};
        if (ui_.button(br, std::to_string(info.cost()), ok)) {
            if (g.recruit(c->id(), t)) {
                drainEvents();
                setStatus(std::string("Recruited: ") + info.name() + ". " + std::to_string(pl.money) + " credits left.");
            }
        }
        if (ui_.hover(rowR))
            ui_.tooltip(std::string(info.name()) + " - " + std::to_string(info.cost()) + " credits\n" + info.description() + "\n" + unitLine(t) +
                        (ok ? "\nClick the price to recruit." : "\n" + why));
        ry += 30.f;
    }

    // Bottom buttons.
    std::vector<int> myCities;
    for (const City& o : g.cities)
        if (o.owner() == viewer_) myCities.push_back(o.id());
    const float fy = cr.position.y + cr.size.y - 22.f;
    auto cycle = [&](int dir) {
        auto it = std::find(myCities.begin(), myCities.end(), c->id());
        if (it == myCities.end()) return;
        const int i = static_cast<int>(it - myCities.begin());
        const int n = static_cast<int>(myCities.size());
        dlgCity_ = myCities[static_cast<size_t>(((i + dir) % n + n) % n)];
    };
    if (ui_.button({{x0 + 4.f, fy}, {80.f, 20.f}}, "< Prev city", myCities.size() > 1)) cycle(-1);
    if (ui_.button({{x0 + 88.f, fy}, {80.f, 20.f}}, "Next city >", myCities.size() > 1)) cycle(1);
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, fy}, {80.f, 20.f}}, "Close")) close = true;
    if (dlg_ == dlgAtStart_ && in_->hit(K::Enter)) close = true;
    if (close) closeDialog();
    if (volleyLead >= 0 && dlg_ == Dlg::None) {
        select(volleyLead);
        setAiming(true, true);
    }
}

void GameScreen::dlgResearch() {
    Game& g = *g_;
    Player& pl = g.players[static_cast<size_t>(viewer_)];
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(568.f, 316.f), "Research: unlock new units", &close);
    {
        const int rpt0 = g.researchPerTurn(viewer_);
        std::string head;
        if (pl.breakthroughs > 0)
            head = "Your new University discovers a unit right now. Click the one you want.";
        else if (rpt0 > 0)
            head = "Click a unit to research it. Points carry over if you switch. You have " + std::to_string(pl.rp) + " points.";
        else
            head = "Build a University in one of your cities to start researching.";
        if (pl.breakthroughs > 0) ui_.rect({{cr.position.x + 2.f, cr.position.y + 2.f}, {cr.size.x - 4.f, 18.f}}, sf::Color(255, 246, 170));
        ui_.text(head, cr.position.x + 8.f, cr.position.y + 4.f, 12, rpt0 > 0 ? pal::Text : pal::Bad, Align::Left, true);
    }
    struct Slot {
        int type, col, row;
    };
    const Slot slots[] = {{U_Infantry, 0, 0},  {U_Recon, 0, 1},      {U_Bazooka, 1, 0}, {U_LightTank, 1, 1},
                          {U_Artillery, 1, 2}, {U_BattleTank, 2, 1}, {U_RocketLauncher, 2, 2}, {U_HeavyTank, 3, 1}};
    const float bw = 128.f, bh = 58.f;
    sf::Vector2f pos[U_Count];
    for (const Slot& s : slots)
        pos[s.type] = {cr.position.x + 8.f + static_cast<float>(s.col) * 140.f, cr.position.y + 28.f + static_cast<float>(s.row) * 66.f};
    for (const Slot& s : slots) {
        const int pre = unitKind(s.type).prerequisite();
        if (pre < 0) continue;
        const sf::Color lc = pl.unlocked[static_cast<size_t>(pre)] ? sf::Color(40, 120, 40) : sf::Color(110, 110, 110);
        const float y = pos[s.type].y + bh / 2.f;
        ui_.rect({{pos[pre].x + bw, y - 1.f}, {pos[s.type].x - pos[pre].x - bw, 2.f}}, lc);
    }
    const bool canPick = g.current == viewer_ && humanTurn();
    for (const Slot& s : slots) {
        const int t = s.type;
        const Unit& info = unitKind(t);
        const sf::FloatRect r{pos[t], {bw, bh}};
        researchBoxes_[t] = r;
        const bool known = pl.unlocked[static_cast<size_t>(t)];
        const bool current = pl.research == t;
        const bool avail = g.canResearch(viewer_, t);
        sf::Color face = known ? sf::Color(176, 222, 170) : (current ? sf::Color(255, 238, 140) : (avail ? sf::Color::White : sf::Color(205, 205, 205)));
        if (avail && !current && ui_.hover(r)) face = sf::Color(214, 224, 255);
        ui_.bevel(r, !current, face);
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {r.position.x + 4.f, r.position.y + 4.f}, 0.75f);
        ui_.text(info.name(), r.position.x + 30.f, r.position.y + 4.f, 11, pal::Text, Align::Left, true);
        std::string sub;
        if (known) sub = info.researchCost() == 0 ? "Known from the start" : "Known";
        else if (current && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (current) sub = std::to_string(pl.rp) + "/" + std::to_string(info.researchCost()) + (researchEta(t).empty() ? "" : ", " + researchEta(t));
        else if (avail && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (avail) sub = std::to_string(info.researchCost()) + " points" + (researchEta(t).empty() ? "" : " (" + researchEta(t) + ")");
        else sub = std::string("Needs ") + unitKind(info.prerequisite()).name();
        ui_.text(sub, r.position.x + 30.f, r.position.y + 18.f, 10, known ? pal::Good : pal::Grey);
        ui_.text("Atk " + std::to_string(info.attack()) + " Def " + std::to_string(info.defense()) + " Mv " + std::to_string(info.moves()),
                 r.position.x + 6.f, r.position.y + 40.f, 10, pal::Grey);
        if (!current) ui_.text(std::to_string(info.cost()) + " cr", r.position.x + bw - 6.f, r.position.y + 40.f, 10, pal::Grey, Align::Right);
        if (current) ui_.progress({{r.position.x + 30.f, r.position.y + 31.f}, {bw - 36.f, 6.f}},
                                  static_cast<float>(pl.rp) / static_cast<float>(info.researchCost()), sf::Color(60, 90, 200));
        if (ui_.hover(r))
            ui_.tooltip(std::string(info.name()) + ": " + info.description() + "\n" + unitLine(t) + "\nCost " + std::to_string(info.cost()) + " credits" +
                        (info.needsFactory() ? ", needs a Factory." : ".") + (avail && !current ? "\nClick to research it next." : ""));
        if (avail && canPick && ui_.clicked(r) && pl.breakthroughs > 0) {
            // The new University's discovery: unlocked on the spot.
            if (g.useBreakthrough(viewer_, t)) {
                drainEvents();
                setStatus(std::string("Your new University discovered the ") + info.name() + ". You can recruit it now.");
                closeDialog();
                return;
            }
        } else if (avail && canPick && ui_.clicked(r)) {
            g.setResearch(viewer_, t);
            snd_.play(Sfx::Click, 40.f);
            setStatus(std::string("Researching the ") + info.name() + (researchEta(t).empty() ? "." : ": ready " + (researchEta(t) == "next turn" ? researchEta(t) : "in " + researchEta(t)) + "."));
        }
    }
    const float fy = cr.position.y + cr.size.y - 22.f;
    const int rpt = g.researchPerTurn(viewer_);
    int unis = 0;
    for (const City& c : g.cities)
        if (c.owner() == viewer_ && c.has(B_University)) ++unis;
    if (rpt > 0)
        ui_.text("Research: +" + std::to_string(rpt) + " points a turn from " + std::to_string(unis) + (unis == 1 ? " University." : " Universities."),
                 cr.position.x + 8.f, fy + 2.f, 12);
    else
        ui_.text("You have no University. Build one in a city to research new units.", cr.position.x + 8.f, fy + 2.f, 12, pal::Bad, Align::Left,
                 true);
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, fy}, {80.f, 20.f}}, "Close") || (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
        close = true;
    if (close) closeDialog();
}

void GameScreen::dlgMenu() {
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(250.f, 262.f), "Game Menu", &close);
    float y = cr.position.y + 6.f;
    auto item = [&](const std::string& label, bool en = true) {
        const bool r = ui_.button({{cr.position.x + 10.f, y}, {cr.size.x - 20.f, 24.f}}, label, en);
        y += 29.f;
        return r;
    };
    if (item("Resume")) close = true;
    if (item("Save game (F5)", !g_->over && anims_.empty())) {
        quickSave();
        close = true;
    }
    if (item("Load saved game (F9)", fileExists(savePath("quicksave")))) pending_ = Action::LoadQuick;
    if (item("How to play")) dlg_ = Dlg::Help;
    ui_.text("Enemy moves:", cr.position.x + 10.f, y + 2.f, 11, pal::Text, Align::Left, true);
    const char* speeds[] = {"Normal", "Fast", "Instant"};
    for (int i = 0; i < 3; ++i)
        if (ui_.button({{cr.position.x + 88.f + static_cast<float>(i) * 50.f, y}, {48.f, 20.f}}, speeds[i], true, aiSpeed == i)) aiSpeed = i;
    y += 29.f;
    if (item("Quit to main menu")) pending_ = Action::ToMenu;
    if (item("Exit Ironmarch")) pending_ = Action::Quit;
    if (close) closeDialog();
}

void GameScreen::dlgHelp() {
    bool close = false;
    static const char* kHelp =
        "GOAL: Take over the land. Each empire starts with a capital and three units. Every other city is neutral. "
        "An empire that loses all its cities is out. The last empire standing wins. If there is a turn limit, the "
        "highest score wins when it runs out.\n"
        "\n"
        "MOVING: Click one of your units (for units inside a city, click the city, then the unit in the city window). "
        "Blue tiles show where it can go this turn and red tiles show enemies it can "
        "attack. Click a blue tile and the unit walks there. Click a red enemy and it moves next to it and attacks; "
        "point at the enemy first to see the damage. Right-click or Esc cancels. Each unit moves once and attacks once "
        "per turn. Grey units have finished.\n"
        "\n"
        "CITIES: Walk any unit into a neutral city to claim it. You can capture an enemy city once nobody is standing "
        "in it. Cities pay tax every turn and protect the units inside (+40% defence). Your city can hold any number of units: when "
        "it is attacked, the unit best able to resist defends. Click your city to build a Factory "
        "(vehicles), a Bank (+50% tax), a University (research points), a Bunker (+40% defence) or a Hospital (faster "
        "healing). Recruit as many units as you can pay for: they appear inside the city "
        "and can act at once.\n"
        "\n"
        "ATTACKING: Press A (or click Attack) to aim the selected unit. The shaded area is everywhere it can hit this "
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
        "KEYS: A attack mode, G attack together, N next unit, Space finish unit, C manage city, R research, Enter end turn, F5 save, F9 load, M sound, "
        "F10 UI size, F11 fullscreen, Esc menu. Hold Space to speed up the enemy turns.";
    // As wide as the screen allows; the text gets smaller if it still does not fit.
    const float ww = std::min(720.f, W_ - 16.f);
    const float wh = std::min(470.f, H_ - 16.f);
    unsigned size = 12;
    float lh = 15.f;
    std::vector<std::string> lines = ui_.wrap(kHelp, ww - 16.f, size);
    while (size > 9 && static_cast<float>(lines.size()) * lh > wh - 56.f) {
        --size;
        lh -= 1.3f;
        lines = ui_.wrap(kHelp, ww - 16.f, size);
    }
    const sf::FloatRect cr = ui_.window(centered(ww, std::min(wh, static_cast<float>(lines.size()) * lh + 40.f)), "How to play", &close);
    float y = cr.position.y + 4.f;
    for (const auto& line : lines) {
        ui_.text(line, cr.position.x + 8.f, y, size);
        y += lh;
    }
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, cr.position.y + cr.size.y - 22.f}, {80.f, 20.f}}, "Close")) close = true;
    if (close) closeDialog();
}

void GameScreen::dlgHandover() {
    const Player& pl = me();
    const sf::FloatRect cr = ui_.window(centered(360.f, 130.f), "Turn " + std::to_string(g_->turn));
    ui_.rect({{cr.position.x + 10.f, cr.position.y + 12.f}, {16.f, 16.f}}, kPlayerColors[pl.color]);
    ui_.text(pl.name + " of the " + pl.empire, cr.position.x + 34.f, cr.position.y + 11.f, 13, pal::Text, Align::Left, true);
    ui_.text("It is your turn.", cr.position.x + 10.f, cr.position.y + 38.f, 12);
    if (ui_.button({{cr.position.x + cr.size.x / 2.f - 60.f, cr.position.y + cr.size.y - 32.f}, {120.f, 26.f}}, "Begin turn") ||
        (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
        closeDialog();
}

void GameScreen::dlgConfirmEnd() {
    const int ready = g_->readyUnits(viewer_);
    const sf::FloatRect cr = ui_.window(centered(330.f, 112.f), "End turn?");
    ui_.text(std::to_string(ready) + (ready == 1 ? " of your units can" : " of your units can") + " still act.", cr.position.x + 10.f,
             cr.position.y + 10.f, 12, pal::Text, Align::Left, true);
    ui_.text("End your turn anyway?", cr.position.x + 10.f, cr.position.y + 28.f, 12);
    const float by = cr.position.y + cr.size.y - 30.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {140.f, 24.f}}, "End turn") || (dlg_ == dlgAtStart_ && in_->hit(K::Enter))) {
        closeDialog();
        endTurnNow();
        return;
    }
    if (ui_.button({{cr.position.x + cr.size.x - 150.f, by}, {140.f, 24.f}}, "Keep playing")) closeDialog();
}

void GameScreen::dlgGameOver() {
    Game& g = *g_;
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(480.f, 320.f), "The game is over", &close);
    const bool won = g.winner == viewer_;
    const std::string head = won ? "Victory!" : (me().alive ? "The game has ended" : "Defeat");
    ui_.text(head, cr.position.x + cr.size.x / 2.f, cr.position.y + 4.f, 24, won ? pal::Good : pal::Bad, Align::Center, true);
    ui_.text(g.overReason, cr.position.x + cr.size.x / 2.f, cr.position.y + 36.f, 12, pal::Text, Align::Center);
    std::vector<const Player*> order;
    for (const Player& p : g.players) order.push_back(&p);
    std::sort(order.begin(), order.end(), [&](const Player* a, const Player* b) { return g.computeScore(a->id) > g.computeScore(b->id); });
    float y = cr.position.y + 60.f;
    ui_.text("Empire", cr.position.x + 30.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Leader", cr.position.x + 180.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Score", cr.position.x + 380.f, y, 11, pal::Text, Align::Right, true);
    ui_.text("Status", cr.position.x + 392.f, y, 11, pal::Text, Align::Left, true);
    y += 16.f;
    for (const Player* p : order) {
        ui_.rect({{cr.position.x + 12.f, y + 2.f}, {12.f, 12.f}}, kPlayerColors[p->color]);
        ui_.text(p->empire, cr.position.x + 30.f, y, 12, pal::Text, Align::Left, p->id == viewer_);
        ui_.text(p->name, cr.position.x + 180.f, y, 12);
        ui_.text(std::to_string(g.computeScore(p->id)), cr.position.x + 380.f, y, 12, pal::Text, Align::Right, true);
        ui_.text(g.winner == p->id ? "Winner" : (p->alive ? "Alive" : "Fallen"), cr.position.x + 392.f, y, 12,
                 g.winner == p->id ? pal::Good : (p->alive ? pal::Text : pal::Bad));
        y += 16.f;
    }
    if (!hofNote_.empty())
        ui_.text(hofNote_, cr.position.x + cr.size.x / 2.f, cr.position.y + cr.size.y - 50.f, 12, pal::Good, Align::Center, true);
    const float by = cr.position.y + cr.size.y - 26.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {120.f, 22.f}}, "View the map")) close = true;
    if (ui_.button({{cr.position.x + cr.size.x - 130.f, by}, {120.f, 22.f}}, "Main menu")) pending_ = Action::ToMenu;
    if (close) closeDialog();
}

}  // namespace im
