#include "ui/dialogs/ResearchDialog.hpp"

#include <algorithm>

#include "ui/GameScreen.hpp"
#include "ui/UnitText.hpp"

namespace im {

void ResearchDialog::draw() {
    Game& g = game();
    Player& pl = g.player(viewer());
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(632.f, 400.f), "Research: unlock new units", &close);
    {
        const int rpt0 = g.researchPerTurn(viewer());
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
    const std::vector<Slot> slots = layOut();
    const float bw = 146.f, bh = 58.f;
    std::vector<sf::Vector2f> pos(U_Count);
    for (const Slot& s : slots)
        pos[static_cast<size_t>(s.type)] = {cr.position.x + 8.f + static_cast<float>(s.col) * 156.f, cr.position.y + 28.f + static_cast<float>(s.row) * 64.f};
    for (const Slot& s : slots) {
        const int pre = unitKind(s.type).prerequisite();
        if (pre < 0) continue;
        const sf::Color lc = pl.knows(pre) ? sf::Color(40, 120, 40) : sf::Color(110, 110, 110);
        const float y = pos[static_cast<size_t>(s.type)].y + bh / 2.f;
        ui_.rect({{pos[static_cast<size_t>(pre)].x + bw, y - 1.f}, {pos[static_cast<size_t>(s.type)].x - pos[static_cast<size_t>(pre)].x - bw, 2.f}}, lc);
    }
    const bool canPick = g.current == viewer() && humanTurn();
    for (const Slot& s : slots) {
        const int t = s.type;
        const Unit& info = unitKind(t);
        const sf::FloatRect r{pos[static_cast<size_t>(t)], {bw, bh}};
        boxes_[t] = r;
        const bool known = pl.knows(t);
        const bool current = pl.research == t;
        const bool avail = g.player(viewer()).canResearch(t);
        sf::Color face = known ? sf::Color(176, 222, 170) : (current ? sf::Color(255, 238, 140) : (avail ? sf::Color::White : sf::Color(205, 205, 205)));
        if (avail && !current && ui_.hover(r)) face = sf::Color(214, 224, 255);
        ui_.bevel(r, !current, face);
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {r.position.x + 4.f, r.position.y + 4.f}, 0.75f);
        ui_.text(info.name(), r.position.x + 30.f, r.position.y + 4.f, 11, pal::Text, Align::Left, true);
        std::string sub;
        if (known) sub = info.researchCost() == 0 ? "Known from the start" : "Known";
        else if (current && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (current) sub = std::to_string(pl.rp) + "/" + std::to_string(info.researchCost()) + (researchEta(game(), viewer(), t).empty() ? "" : ", " + researchEta(game(), viewer(), t));
        else if (avail && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (avail) sub = std::to_string(info.researchCost()) + " points" + (researchEta(game(), viewer(), t).empty() ? "" : " (" + researchEta(game(), viewer(), t) + ")");
        else sub = std::string("Needs ") + unitKind(info.prerequisite()).name();
        ui_.text(sub, r.position.x + 30.f, r.position.y + 18.f, 10, known ? pal::Good : pal::Grey);
        ui_.text("Atk " + (info.attack() > 0 ? std::to_string(info.attack()) : "-") + " Def " + std::to_string(info.defense()) + " Mv " + std::to_string(info.moves()),
                 r.position.x + 6.f, r.position.y + 40.f, 10, pal::Grey);
        if (!current) ui_.text(std::to_string(info.cost()) + " cr", r.position.x + bw - 6.f, r.position.y + 40.f, 10, pal::Grey, Align::Right);
        if (current) ui_.progress({{r.position.x + 30.f, r.position.y + 31.f}, {bw - 36.f, 6.f}},
                                  static_cast<float>(pl.rp) / static_cast<float>(info.researchCost()), sf::Color(60, 90, 200));
        if (ui_.hover(r))
            ui_.tooltip(std::string(info.name()) + ": " + info.description() + "\n" + unitLine(t) + "\nCost " + std::to_string(info.cost()) + " credits" +
                        (info.needsFactory() ? ", needs a Factory." : ".") + (avail && !current ? "\nClick to research it next." : ""));
        if (avail && canPick && ui_.clicked(r) && pl.breakthroughs > 0) {
            // The new University's discovery: unlocked on the spot.
            if (discover(t)) {
                dismiss();
                return;
            }
        } else if (avail && canPick && ui_.clicked(r)) {
            g.setResearch(viewer(), t);
            snd_.play(Sfx::Click, 40.f);
            setStatus(std::string("Researching the ") + info.name() + (researchEta(game(), viewer(), t).empty() ? "." : ": ready " + (researchEta(game(), viewer(), t) == "next turn" ? researchEta(game(), viewer(), t) : "in " + researchEta(game(), viewer(), t)) + "."));
        }
    }
    const float fy = cr.position.y + cr.size.y - 22.f;
    const int rpt = g.researchPerTurn(viewer());
    int unis = 0;
    for (const City& c : g.cities)
        if (c.owner() == viewer() && c.has(B_University)) ++unis;
    if (rpt > 0)
        ui_.text("Research: +" + std::to_string(rpt) + " points a turn from " + std::to_string(unis) + (unis == 1 ? " University." : " Universities."),
                 cr.position.x + 8.f, fy + 2.f, 12);
    else
        ui_.text("You have no University. Build one in a city to research new units.", cr.position.x + 8.f, fy + 2.f, 12, pal::Bad, Align::Left,
                 true);
    if (closeButton(cr) || enterPressed())
        close = true;
    if (close) dismiss();
}

void ResearchDialog::closing() {
    // Closing without a pick still gives the new University's unit: the one highlighted.
    if (me().breakthroughs > 0 && game().current == viewer() && me().research >= 0) discover(me().research);
}

bool ResearchDialog::discover(int type) {
    if (!game().useBreakthrough(viewer(), type)) return false;
    screen_.playEvents();
    setStatus("Your new University discovered the " + unitKind(type).name() + ". You can recruit it now.");
    return true;
}

std::vector<ResearchDialog::Slot> ResearchDialog::layOut() {
    constexpr int kColumns = 4;
    std::vector<Slot> slots;
    const auto isTaken = [&](int col, int row) {
        return std::any_of(slots.begin(), slots.end(), [&](const Slot& s) { return s.col == col && s.row == row; });
    };
    for (int t = 0; t < U_Count; ++t)
        if (const UnitStats& s = unitKind(t).stats(); s.researchColumn >= 0) slots.push_back({t, s.researchColumn, s.researchRow});
    for (int t = 0; t < U_Count; ++t) {
        if (unitKind(t).stats().researchColumn >= 0) continue;
        int place = 0;
        while (isTaken(place % kColumns, place / kColumns)) ++place;
        slots.push_back({t, place % kColumns, place / kColumns});
    }
    return slots;
}

sf::Vector2f ResearchDialog::rowOf(int type) const {
    const auto it = boxes_.find(type);
    return it == boxes_.end() ? Dialog::rowOf(type) : it->second.getCenter();
}

}  // namespace im
