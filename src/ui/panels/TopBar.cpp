#include "ui/panels/TopBar.hpp"

#include <algorithm>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitText.hpp"
#include "ui/dialogs/HelpDialog.hpp"
#include "ui/dialogs/MenuDialog.hpp"
#include "ui/dialogs/ResearchDialog.hpp"

namespace im {

using namespace screen;

void TopBar::draw(sf::FloatRect area) {
    Game& g = game();
    const Player& pl = me();
    ui_.bevel(area, true);
    float x = 3.f;
    auto btn = [&](const std::string& label, float w) {
        const bool r = ui_.button({{x, 3.f}, {w, 16.f}}, label);
        x += w + 2.f;
        return r;
    };
    if (btn("Menu", 44.f)) screen_.open<MenuDialog>();
    if (btn("Research", 62.f)) screen_.open<ResearchDialog>();
    if (btn("Help", 40.f)) screen_.open<HelpDialog>();
    x += 8.f;
    const int shownTurn = g.settings.turnLimit > 0 ? std::min(g.turn, g.settings.turnLimit) : g.turn;
    x += ui_.text("Turn " + std::to_string(shownTurn) + (g.settings.turnLimit > 0 ? " / " + std::to_string(g.settings.turnLimit) : ""), x, 3.f,
                  12, pal::Text, Align::Left, true) +
         14.f;
    ui_.sprite(art_.atlas, art_.icon(Icon::Money), {x, 3.f});
    x += 18.f;
    const float mx = x;
    x += ui_.text(std::to_string(pl.money), x, 3.f, 12, pal::Text, Align::Left, true) + 4.f;
    x += ui_.text("(" + plus(g.income(viewer())) + " a turn)", x, 3.f, 11, pal::Grey) + 14.f;
    if (ui_.hover({{mx - 18.f, 2.f}, {x - mx + 18.f, 18.f}})) ui_.tooltip("Credits. Your cities pay tax and your Trucks bring in what your mines make, at the start of your turn.");
    ui_.sprite(art_.atlas, art_.icon(Icon::Research), {x, 3.f});
    x += 18.f;
    const int rpt = g.researchPerTurn(viewer());
    std::string research;
    sf::Color rc = pal::Text;
    if (pl.breakthroughs > 0 && pl.research >= 0) {
        research = "New University: pick a unit to unlock now!";
        rc = sf::Color(0, 0, 170);
    } else if (pl.research >= 0 && rpt > 0)
        research = std::string(unitKind(pl.research).name()) + " " + std::to_string(pl.rp) + "/" + std::to_string(unitKind(pl.research).researchCost()) +
                   " (+" + std::to_string(rpt) + ", ready " + (researchEta(g, viewer(), pl.research) == "next turn" ? "next turn" : "in " + researchEta(g, viewer(), pl.research)) + ")";
    else if (pl.research < 0)
        research = "All units known";
    else {
        research = "No University: build one to research new units";
        rc = pal::Bad;
    }
    const float rw = ui_.text(research, x, 3.f, 12, rc);
    if (ui_.hover({{x - 18.f, 2.f}, {rw + 18.f, 18.f}}))
        ui_.tooltip("Research unlocks new unit types. Universities produce research points. Click to choose what to research.");
    if (ui_.clicked({{x - 18.f, 2.f}, {rw + 18.f, 18.f}})) screen_.open<ResearchDialog>();
    x += rw;

    const Player& cur = g.player(g.current);
    const bool aiMoving = !g.over && !cur.human;
    const std::string who = !aiMoving ? pl.empire
                            : g.players.size() > 8 ? "Rivals are moving: " + std::to_string(g.current) + " of " + std::to_string(g.players.size() - 1)
                                                   : cur.empire + " is moving...";
    const float ew = ui_.textWidth(who, 12, true);
    const float ex = area.size.x - ew - 8.f;
    if (ex > x + 20.f) {
        const sf::Color col = kPlayerColors[(aiMoving ? cur : pl).color];
        ui_.rect({{ex - 15.f, 5.f}, {11.f, 11.f}}, pal::Dark);
        ui_.rect({{ex - 14.f, 6.f}, {9.f, 9.f}}, col);
        ui_.text(who, ex, 3.f, 12, aiMoving ? pal::Bad : pal::Text, Align::Left, true);
    }
}

}  // namespace im
