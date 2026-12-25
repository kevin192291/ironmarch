#include "ui/panels/TilePanel.hpp"

#include <algorithm>
#include <vector>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"

namespace im {

using namespace screen;

float TilePanel::draw(float x, float y, float w) {
    constexpr float kHeight = 134.f;
    ui_.groupBox({{x, y}, {w, kHeight}}, "Tile");
    const P tile = screen_.hover() != kNoPos ? screen_.hover() : screen_.inspected();
    if (!game().map.inBounds(tile)) {
        ui_.text("Point at a tile for details.", x + 7.f, y + 14.f, 11, pal::Grey);
        return kHeight;
    }
    const City* c = game().cityAt(tile);
    const float next = c ? drawCity(*c, x, y + 13.f, w) : drawLand(tile, x, y + 13.f, w);
    drawUnits(tile, x, next, w);
    if (c && c->owner() == viewer() && humanTurn() &&
        ui_.button({{x + 6.f, y + kHeight - 22.f}, {w - 12.f, 17.f}}, "Manage " + c->name() + " (C)", game().current == viewer()))
        screen_.openCity(c->id());
    if (const Mine* m = game().mineAt(tile);
        m && ui_.button({{x + 6.f, y + kHeight - 22.f}, {w - 12.f, 17.f}}, std::string("Look at the ") + m->name() + " (C)", !game().placing))
        screen_.openMine(game().map.at(tile).mine);
    return kHeight;
}

float TilePanel::drawCity(const City& c, float x, float ly, float w) {
    const Game& g = game();
    const std::string owner = c.owner() < 0 ? "Neutral" : g.player(c.owner()).empire;
    ui_.text(c.name(), x + 7.f, ly, 12, pal::Text, Align::Left, true);
    ui_.text(std::string(c.sizeName()), x + w - 7.f, ly, 11, pal::Grey, Align::Right);
    ly += 15.f;
    ui_.text(owner, x + 7.f, ly, 11, c.owner() < 0 ? pal::Grey : pal::Text);
    ui_.text("Tax +" + std::to_string(c.tax()), x + w - 7.f, ly, 11, pal::Text, Align::Right);
    ly += 14.f;
    if (c.owner() < 0) {
        ui_.text("Walk a unit in to claim it.", x + 7.f, ly, 11, pal::Good);
        ly += 14.f;
    } else {
        float ix = x + 7.f;
        for (int b = 0; b < B_Count; ++b)
            if (c.has(static_cast<size_t>(b))) {
                ui_.sprite(art_.atlas, art_.buildingIcon(b), {ix, ly});
                ix += 18.f;
            }
        if (ix == x + 7.f) ui_.text("No buildings yet.", ix, ly, 11, pal::Grey);
        ly += 18.f;
    }
    ui_.text("Defence +" + std::to_string(g.defensePct(c.pos())) + "% for units inside", x + 7.f, ly, 11);
    ly += 14.f;
    return ly;
}

float TilePanel::drawLand(P tp, float x, float ly, float w) {
    const Game& g = game();
    const Tile& tile = g.map.at(tp);
    std::string name = terrainInfo(tile.terrain).name;
    if (tile.road) name = tile.terrain == Terrain::Water ? "Bridge" : name + " with a road";
    const Mine* mine = g.mineAt(tp);
    if (mine) name = mine->name();
    if (mine && mine->factory) name += " with a factory";
    ui_.text(name, x + 7.f, ly, 12, pal::Text, Align::Left, true);
    ly += 15.f;
    if (mine) {
        ui_.text(!mine->open ? "Closed: needs a Bulldozer." : g.truckAt(*mine) ? "Open: a Truck brings in +" + std::to_string(mine->yield()) + "."
                                                                     : "Open, no Truck: " + std::to_string(mine->stock) + " waiting.",
                 x + 7.f, ly, 11, pal::Good);
        ui_.text("+" + std::to_string(mine->yield()), x + w - 7.f, ly - 15.f, 11, pal::Text, Align::Right);
        ly += 14.f;
    }
    if (tile.terrain == Terrain::Water && !tile.road) {
        ui_.text("Only aircraft can cross water.", x + 7.f, ly, 11, pal::Grey);
        ly += 14.f;
    } else {
        ui_.text("Defence +" + std::to_string(g.defensePct(tp)) + "%", x + 7.f, ly, 11);
        ly += 14.f;
        auto cost = [&](MoveClass mc) {
            const int v = g.map.moveCost(tp, mc);
            return v >= kImpassable ? std::string("no") : std::to_string(v);
        };
        ui_.text("Move cost: foot " + cost(MC_Foot) + ", wheels " + cost(MC_Wheels) + ", tracks " + cost(MC_Tracks), x + 7.f, ly, 10,
                 pal::Grey);
        ly += 14.f;
    }
    return ly;
}

void TilePanel::drawUnits(P tp, float x, float ly, float w) {
    const Game& g = game();
    const Unit* tu = g.unitAt(tp, viewer());
    const std::vector<int> here = g.unitsAt(tp, viewer());
    if (here.size() == 1) {
        const Player& op = g.player(tu->owner());
        ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
        ui_.text(op.adjective() + " " + unitKind(tu->type()).name() + ", HP " + std::to_string(tu->hp()) +
                     (tu->cargo().empty() || tu->owner() != viewer() ? "" : ", " + std::to_string(tu->cargo().size()) + " aboard"), x + 19.f, ly, 11);
    } else if (here.size() > 1) {
        // A garrison: one small icon per unit; click one of yours to select it.
        const Player& op = g.player(tu->owner());
        ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
        const bool mixed = std::any_of(here.begin(), here.end(), [&](int id) { return g.unit(id)->owner() != tu->owner(); });
        ui_.text(std::to_string(here.size()) + " " + (mixed ? "units (two empires)" : op.adjective() + " units"), x + 19.f, ly, 11);
        float ix = x + 6.f;
        // As many icons as fit, then "+N more".
        const size_t fit = static_cast<size_t>((w - 12.f) / 33.f);
        const size_t shown = here.size() > fit ? fit - 1 : here.size();
        if (here.size() > shown)
            ui_.text("+" + std::to_string(here.size() - shown) + " more", x + 6.f + 33.f * static_cast<float>(shown) + 2.f, ly + 17.f, 11, pal::Grey);
        for (size_t k = 0; k < shown; ++k) {
            const Unit* hu = g.unit(here[k]);
            if (!hu) continue;
            const sf::FloatRect cell{{ix, ly + 14.f}, {31.f, 18.f}};
            const bool isSel = hu->id() == screen_.selectedId();
            const bool ready = hu->owner() == viewer() && g.canAct(*hu) && g.current == viewer();
            if (isSel) ui_.rect(cell, sf::Color(255, 230, 60));
            ui_.sprite(art_.atlas, art_.unit(hu->type(), g.player(hu->owner()).color), {ix + 1.f, ly + 15.f}, 0.5f,
                       ready || hu->owner() != viewer() ? sf::Color::White : sf::Color(120, 120, 120));
            ui_.text(std::to_string(hu->hp()), ix + 18.f, ly + 17.f, 10, hu->hp() < kMaxHp ? pal::Bad : pal::Text);
            if (ui_.hover(cell))
                ui_.tooltip(std::string(unitKind(hu->type()).name()) + ", HP " + std::to_string(hu->hp()) + "/10" +
                            (hu->owner() != viewer() ? "" : ready ? "\nOpen the city to give it orders." : "\nFinished for this turn."));
            ix += 33.f;
        }
    }
}

}  // namespace im
