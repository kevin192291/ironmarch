// GameScreen: the top bar, side panel, status bar and banner.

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

// ---------------------------------------------------------------- panels

void GameScreen::drawTopBar() {
    Game& g = *g_;
    const Player& pl = me();
    ui_.bevel(rTop_, true);
    float x = 3.f;
    auto btn = [&](const std::string& label, float w) {
        const bool r = ui_.button({{x, 3.f}, {w, 16.f}}, label);
        x += w + 2.f;
        return r;
    };
    if (btn("Menu", 44.f)) dlg_ = Dlg::Menu;
    if (btn("Research", 62.f)) dlg_ = Dlg::Research;
    if (btn("Help", 40.f)) dlg_ = Dlg::Help;
    x += 8.f;
    const int shownTurn = g.settings.turnLimit > 0 ? std::min(g.turn, g.settings.turnLimit) : g.turn;
    x += ui_.text("Turn " + std::to_string(shownTurn) + (g.settings.turnLimit > 0 ? " / " + std::to_string(g.settings.turnLimit) : ""), x, 3.f,
                  12, pal::Text, Align::Left, true) +
         14.f;
    ui_.sprite(art_.atlas, art_.icon(Icon::Money), {x, 3.f});
    x += 18.f;
    const float mx = x;
    x += ui_.text(std::to_string(pl.money), x, 3.f, 12, pal::Text, Align::Left, true) + 4.f;
    x += ui_.text("(" + plus(g.income(viewer_)) + " a turn)", x, 3.f, 11, pal::Grey) + 14.f;
    if (ui_.hover({{mx - 18.f, 2.f}, {x - mx + 18.f, 18.f}})) ui_.tooltip("Credits. Every city you own pays tax at the start of your turn.");
    ui_.sprite(art_.atlas, art_.icon(Icon::Research), {x, 3.f});
    x += 18.f;
    const int rpt = g.researchPerTurn(viewer_);
    std::string research;
    sf::Color rc = pal::Text;
    if (pl.breakthroughs > 0 && pl.research >= 0) {
        research = "New University: pick a unit to unlock now!";
        rc = sf::Color(0, 0, 170);
    } else if (pl.research >= 0 && rpt > 0)
        research = std::string(unitKind(pl.research).name()) + " " + std::to_string(pl.rp) + "/" + std::to_string(unitKind(pl.research).researchCost()) +
                   " (+" + std::to_string(rpt) + ", ready " + (researchEta(pl.research) == "next turn" ? "next turn" : "in " + researchEta(pl.research)) + ")";
    else if (pl.research < 0)
        research = "All units known";
    else {
        research = "No University: build one to research new units";
        rc = pal::Bad;
    }
    const float rw = ui_.text(research, x, 3.f, 12, rc);
    if (ui_.hover({{x - 18.f, 2.f}, {rw + 18.f, 18.f}}))
        ui_.tooltip("Research unlocks new unit types. Universities produce research points. Click to choose what to research.");
    if (ui_.clicked({{x - 18.f, 2.f}, {rw + 18.f, 18.f}})) dlg_ = Dlg::Research;
    x += rw;

    const Player& cur = g.players[static_cast<size_t>(g.current)];
    const bool aiMoving = !g.over && !cur.human;
    const std::string who = aiMoving ? cur.empire + " is moving..." : pl.empire;
    const float ew = ui_.textWidth(who, 12, true);
    const float ex = W_ - ew - 8.f;
    if (ex > x + 20.f) {
        const sf::Color col = kPlayerColors[(aiMoving ? cur : pl).color];
        ui_.rect({{ex - 15.f, 5.f}, {11.f, 11.f}}, pal::Dark);
        ui_.rect({{ex - 14.f, 6.f}, {9.f, 9.f}}, col);
        ui_.text(who, ex, 3.f, 12, aiMoving ? pal::Bad : pal::Text, Align::Left, true);
    }
}

void GameScreen::drawSide() {
    Game& g = *g_;
    ui_.bevel(rSide_, true);
    const float x = rSide_.position.x + 5.f;
    const float w = kSideW - 10.f;
    float y = rSide_.position.y + 4.f;

    // --- selected unit
    Unit* su = selected();
    const int squadN = su ? static_cast<int>(g.squad(*su).size()) : 0;  // ready units of its kind sharing its city
    const sf::FloatRect ub{{x, y}, {w, squadN >= 2 ? 156.f : 134.f}};
    ui_.groupBox(ub, "Selected unit");
    if (su) {
        const Unit& info = unitKind(su->type());
        ui_.sunken({{x + 6.f, y + 16.f}, {38.f, 38.f}}, sf::Color(86, 140, 52));
        ui_.sprite(art_.atlas, art_.unit(su->type(), me().color), {x + 9.f, y + 19.f});
        ui_.text(info.name(), x + 50.f, y + 13.f, 12, pal::Text, Align::Left, true);
        ui_.text("HP " + std::to_string(su->hp()) + "/10", x + 50.f, y + 28.f, 11);
        ui_.progress({{x + 100.f, y + 31.f}, {w - 106.f, 8.f}}, static_cast<float>(su->hp()) / kMaxHp,
                     su->hp() > 6 ? sf::Color(40, 180, 40) : (su->hp() > 3 ? sf::Color(220, 180, 20) : sf::Color(210, 40, 30)));
        ui_.text("Attack " + std::to_string(info.attack()) + "   Defence " + std::to_string(info.defense()), x + 50.f, y + 42.f, 11);
        std::string mv = "Move " + std::to_string(info.moves()) + " (" + moveClassName(info.moveClass()) + ")";
        if (info.maxRange() > 1) mv += "  Range " + std::to_string(info.minRange()) + "-" + std::to_string(info.maxRange());
        ui_.text(mv, x + 8.f, y + 58.f, 11);
        const bool gun = info.maxRange() > 1;
        std::string st = !su->hasMoved() ? (gun ? "Ready: move or fire, not both." : "Ready: can move and attack.")
                                    : (g.canAct(*su) ? "Moved: can still attack." : "Finished for this turn.");
        ui_.text(st, x + 8.f, y + 72.f, 11, su->hasMoved() ? pal::Grey : pal::Good);
        const float bw = (w - 16.f) / 2.f;
        const bool ok = canCommand();
        const float by = y + 90.f;
        if (ui_.button({{x + 6.f, by}, {bw, 19.f}}, "Move", ok, !aiming_) && aiming_) setAiming(false);
        const bool canAim = ok && g.canAct(*su) && !(gun && su->hasMoved());
        const sf::FloatRect ab{{x + 10.f + bw, by}, {bw, 19.f}};
        if (ui_.button(ab, "Attack (A)", canAim, aiming_ && !volley_)) setAiming(!(aiming_ && !volley_), false);
        if (ui_.hover(ab))
            ui_.tooltip(gun && su->hasMoved() ? "Guns cannot fire after moving."
                                         : "Aim: shows how far this unit can hit, and marks the enemies in reach with a crosshair.");
        if (squadN >= 2) {
            // Several of this kind in the city: one order for all of them.
            const sf::FloatRect vb{{x + 6.f, by + 22.f}, {w - 12.f, 19.f}};
            const std::string label = "All " + std::to_string(squadN) + (gun ? " fire together (G)" : " attack together (G)");
            if (ui_.button(vb, label, canAim, aiming_ && volley_)) setAiming(!(aiming_ && volley_), true);
            if (ui_.hover(vb))
                ui_.tooltip("Attack together: all " + std::to_string(squadN) + " ready " + plural(su->type(), squadN) +
                            " in this city aim as one.\nClick an enemy: they " + (gun ? "fire" : "attack") +
                            " one after another until it is destroyed,\nand the rest stay ready for the next target." +
                            (gun ? "" : "\nUnits not next to the enemy step out of the city to attack."));
        }
        if (ui_.button({{x + 6.f, y + ub.size.y - 22.f}, {bw, 17.f}}, "Done (Space)", ok)) {
            g.wait(su->id());
            deselect();
        }
        if (ui_.button({{x + 10.f + bw, y + ub.size.y - 22.f}, {bw, 17.f}}, "Next (N)", ok)) selectNext();
    } else {
        float ty = y + 15.f;
        const int ready = g.readyUnits(viewer_);
        std::string msg = humanTurn() ? (ready > 0 ? "Click one of your units on the map. Units in a city: click the city, then the unit. " +
                                                         std::to_string(ready) + (ready == 1 ? " unit" : " units") + " can still act."
                                                   : "All your units have acted. End the turn when you are ready.")
                                      : "Please wait while the other empires move.";
        for (const auto& line : ui_.wrap(msg, w - 14.f, 11)) {
            ui_.text(line, x + 7.f, ty, 11, pal::Grey);
            ty += 13.f;
        }
        if (ui_.button({{x + 6.f, y + ub.size.y - 22.f}, {w - 12.f, 17.f}}, "Select next unit (N)", canCommand() && ready > 0)) selectNext();
    }
    y += ub.size.y + 3.f;

    // --- tile under the mouse (or last clicked)
    const sf::FloatRect tb{{x, y}, {w, 134.f}};
    ui_.groupBox(tb, "Tile");
    const P tp = hover_ != kNoPos ? hover_ : inspect_;
    if (tp != kNoPos && g.map.inBounds(tp)) {
        float ly = y + 13.f;
        const Tile& tile = g.map.at(tp);
        const City* c = g.cityAt(tp);
        const Unit* tu = g.unitAt(tp);
        if (c) {
            const std::string owner = c->owner() < 0 ? "Neutral" : g.players[static_cast<size_t>(c->owner())].empire;
            ui_.text(c->name(), x + 7.f, ly, 12, pal::Text, Align::Left, true);
            ui_.text(std::string(c->sizeName()), x + w - 7.f, ly, 11, pal::Grey, Align::Right);
            ly += 15.f;
            ui_.text(owner, x + 7.f, ly, 11, c->owner() < 0 ? pal::Grey : pal::Text);
            ui_.text("Tax +" + std::to_string(c->tax()), x + w - 7.f, ly, 11, pal::Text, Align::Right);
            ly += 14.f;
            if (c->owner() < 0) {
                ui_.text("Walk a unit in to claim it.", x + 7.f, ly, 11, pal::Good);
                ly += 14.f;
            } else {
                float ix = x + 7.f;
                for (int b = 0; b < B_Count; ++b)
                    if (c->has(static_cast<size_t>(b))) {
                        ui_.sprite(art_.atlas, art_.buildingIcon(b), {ix, ly});
                        ix += 18.f;
                    }
                if (ix == x + 7.f) ui_.text("No buildings yet.", ix, ly, 11, pal::Grey);
                ly += 18.f;
            }
            ui_.text("Defence +" + std::to_string(g.defensePct(tp)) + "% for units inside", x + 7.f, ly, 11);
            ly += 14.f;
        } else {
            std::string name = terrainInfo(tile.terrain).name;
            if (tile.road) name += " with a road";
            ui_.text(name, x + 7.f, ly, 12, pal::Text, Align::Left, true);
            ly += 15.f;
            if (tile.terrain == Terrain::Water) {
                ui_.text("No unit can enter water.", x + 7.f, ly, 11, pal::Grey);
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
        }
        const std::vector<int> here = g.unitsAt(tp);
        if (here.size() == 1) {
            const Player& op = g.players[static_cast<size_t>(tu->owner())];
            ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
            ui_.text(op.adjective() + " " + unitKind(tu->type()).name() + ", HP " + std::to_string(tu->hp()), x + 19.f, ly, 11);
        } else if (here.size() > 1) {
            // A garrison: one small icon per unit; click one of yours to select it.
            const Player& op = g.players[static_cast<size_t>(tu->owner())];
            ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
            ui_.text(std::to_string(here.size()) + " " + op.adjective() + " units", x + 19.f, ly, 11);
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
                const bool isSel = hu->id() == sel_;
                const bool ready = hu->owner() == viewer_ && g.canAct(*hu) && g.current == viewer_;
                if (isSel) ui_.rect(cell, sf::Color(255, 230, 60));
                ui_.sprite(art_.atlas, art_.unit(hu->type(), op.color), {ix + 1.f, ly + 15.f}, 0.5f,
                           ready || hu->owner() != viewer_ ? sf::Color::White : sf::Color(120, 120, 120));
                ui_.text(std::to_string(hu->hp()), ix + 18.f, ly + 17.f, 10, hu->hp() < kMaxHp ? pal::Bad : pal::Text);
                if (ui_.hover(cell))
                    ui_.tooltip(std::string(unitKind(hu->type()).name()) + ", HP " + std::to_string(hu->hp()) + "/10" +
                                (hu->owner() != viewer_ ? "" : ready ? "\nOpen the city to give it orders." : "\nFinished for this turn."));
                ix += 33.f;
            }
        }
        if (c && c->owner() == viewer_ && humanTurn()) {
            if (ui_.button({{x + 6.f, y + tb.size.y - 22.f}, {w - 12.f, 17.f}}, "Manage " + c->name() + " (C)", g.current == viewer_))
                openCity(c->id());
        }
    } else {
        ui_.text("Point at a tile for details.", x + 7.f, y + 14.f, 11, pal::Grey);
    }
    y += tb.size.y + 3.f;

    // --- message log
    const float endY = rSide_.position.y + rSide_.size.y - 40.f;
    const sf::FloatRect lb{{x, y}, {w, std::max(40.f, endY - y)}};
    ui_.sunken(lb, sf::Color::White);
    struct Line {
        std::string text;
        sf::Color color;
        P where;
        bool first;
    };
    std::vector<Line> lines;
    int counted = 0;
    for (auto it = g.log.rbegin(); it != g.log.rend() && counted < 40; ++it) {
        if (it->player >= 0 && it->player != viewer_) continue;
        ++counted;
        const auto wrapped = ui_.wrap(it->text, lb.size.x - 10.f, 11);
        for (size_t k = wrapped.size(); k-- > 0;) lines.push_back({wrapped[k], msgColor(it->kind), it->where, k == 0});
    }
    std::reverse(lines.begin(), lines.end());
    const int visible = static_cast<int>((lb.size.y - 4.f) / 12.f);
    if (ui_.hover(lb) && in_->wheel != 0.f) logScroll_ += in_->wheel > 0 ? 2 : -2;
    logScroll_ = std::clamp(logScroll_, 0, std::max(0, static_cast<int>(lines.size()) - visible));
    const int end = static_cast<int>(lines.size()) - logScroll_;
    const int start = std::max(0, end - visible);
    float ly = lb.position.y + 2.f;
    for (int i = start; i < end; ++i) {
        const Line& l = lines[static_cast<size_t>(i)];
        const sf::FloatRect r{{lb.position.x + 2.f, ly}, {lb.size.x - 4.f, 12.f}};
        if (l.where != kNoPos && ui_.hover(r)) {
            ui_.rect(r, sf::Color(220, 230, 255));
            if (ui_.clicked(r)) {
                ping_ = l.where;
                pingTime_ = 1.6f;
            }
        }
        ui_.text(l.text, lb.position.x + (l.first ? 4.f : 10.f), ly - 1.f, 11, l.color);
        ly += 12.f;
    }

    // --- end turn
    const sf::FloatRect eb{{x, rSide_.position.y + rSide_.size.y - 36.f}, {w, 32.f}};
    if (g.over) {
        if (ui_.button(eb, "Game over")) dlg_ = Dlg::GameOver;
    } else {
        const bool flash = canCommand() && g.readyUnits(viewer_) == 0 && std::fmod(time_, 1.f) < 0.5f;
        if (ui_.button(eb, flash ? "> End Turn <" : "End Turn (Enter)", canCommand())) requestEndTurn();
    }
}

void GameScreen::drawStatusBar() {
    ui_.bevel(rStatus_, true);
    const sf::FloatRect inner{{rStatus_.position.x + 2.f, rStatus_.position.y + 2.f}, {rStatus_.size.x - 4.f, rStatus_.size.y - 4.f}};
    ui_.sunken(inner, pal::Face);
    const bool showStatus = statusTime_ > 0.f && !status_.empty();
    ui_.text(showStatus ? status_ : hint_, inner.position.x + 5.f, inner.position.y, 11, showStatus ? pal::Bad : pal::Text);
}

void GameScreen::drawBanner() {
    if (bannerTime_ <= 0.f || banner_.empty()) return;
    const float a = std::clamp(bannerTime_ / 0.4f, 0.f, 1.f);
    const float w = std::max(ui_.textWidth(banner_, 22, true), ui_.textWidth(bannerSub_, 12)) + 40.f;
    const sf::FloatRect r{{rMap_.position.x + (rMap_.size.x - w) / 2.f, rMap_.position.y + 14.f}, {w, 52.f}};
    ui_.rect(r, sf::Color(0, 0, 0, static_cast<uint8_t>(170 * a)));
    ui_.frame(r, sf::Color(255, 220, 120, static_cast<uint8_t>(200 * a)));
    ui_.text(banner_, r.position.x + w / 2.f, r.position.y + 4.f, 22, sf::Color(255, 230, 140, static_cast<uint8_t>(255 * a)), Align::Center,
             true);
    ui_.text(bannerSub_, r.position.x + w / 2.f, r.position.y + 32.f, 12, sf::Color(235, 235, 235, static_cast<uint8_t>(255 * a)),
             Align::Center);
}

}  // namespace im
