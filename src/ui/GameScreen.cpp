// GameScreen: setup, the frame loop and layout.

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

int GameScreen::aiSpeed = 0;

GameScreen::GameScreen(Ui& ui, Art& art, Sound& sound, std::unique_ptr<Game> game)
    : ui_(ui), art_(art), snd_(sound), g_(std::move(game)) {
    mapText_ = std::make_unique<sf::Text>(ui_.fontBold, "", 12);
    for (const Player& p : g_->players)
        if (p.human) {
            viewer_ = p.id;
            break;
        }
    if (g_->players[static_cast<size_t>(g_->current)].human) viewer_ = g_->current;
    g_->events.clear();  // what happened before this screen existed is not replayed
}

void GameScreen::setStatus(const std::string& s) {
    status_ = s;
    statusTime_ = 4.f;
}

bool GameScreen::humanTurn() const { return !g_->over && g_->players[static_cast<size_t>(g_->current)].human; }

bool GameScreen::canCommand() const {
    return humanTurn() && g_->current == viewer_ && anims_.empty() && dlg_ == Dlg::None;
}

sf::FloatRect GameScreen::centered(float w, float h) const {
    w = std::min(w, W_ - 8.f);
    h = std::min(h, H_ - 8.f);
    return {{std::round((W_ - w) / 2.f), std::round((H_ - h) / 2.f)}, {w, h}};
}

std::string GameScreen::unitLine(int type) const {
    const Unit& u = unitKind(type);
    std::string s = "Atk " + std::to_string(u.attack()) + "  Def " + std::to_string(u.defense()) + "  Move " + std::to_string(u.moves());
    if (u.isRanged()) s += "  Range " + std::to_string(u.minRange()) + "-" + std::to_string(u.maxRange());
    return s;
}

std::string GameScreen::unitLabel(int uid) const {
    const Unit* u = g_->unit(uid);
    for (const Ghost& gh : ghosts_)
        if (gh.u->id() == uid) u = gh.u.get();
    if (!u) return "unit";
    const std::string adj = u->owner() == viewer_ ? "your" : g_->players[static_cast<size_t>(u->owner())].adjective();
    return adj + " " + u->name();
}

void GameScreen::openDialog(const std::string& which) {
    if (which == "city") {
        for (const City& c : g_->cities)
            if (c.owner() == viewer_) {
                openCity(c.id());
                return;
            }
    }
    if (which == "research") dlg_ = Dlg::Research;
    if (which == "help") dlg_ = Dlg::Help;
    if (which == "menu") dlg_ = Dlg::Menu;
    if (which == "gameover") dlg_ = Dlg::GameOver;
    if (which == "select") {
        // Prefer a unit that has someone to attack, so the screenshot shows both colours.
        int pick = -1;
        for (const Unit& u : g_->units)
            if (u.owner() == viewer_ && g_->canAct(u)) {
                if (pick < 0) pick = u.id();
                if (!g_->attackTargets(u).empty()) {
                    pick = u.id();
                    break;
                }
            }
        if (pick >= 0) select(pick);
    }
}

void GameScreen::openCity(int cityId) {
    dlgCity_ = cityId;
    dlg_ = Dlg::City;
    cityScrollFor_ = -1;  // the unit list starts at the top each time the window opens
    snd_.play(Sfx::Click, 40.f);
}

void GameScreen::closeDialog() {
    if (dlg_ == Dlg::Research) {
        // Closing without a pick still gives the new University's unit: the one highlighted.
        Player& p = me();
        if (p.breakthroughs > 0 && g_->current == viewer_ && p.research >= 0) {
            const int t = p.research;
            if (g_->useBreakthrough(viewer_, t)) {
                drainEvents();
                setStatus(std::string("Your new University discovered the ") + unitKind(t).name() + ". You can recruit it now.");
            }
        }
        if (researchIntro_) {
            // Back to the city it was bought in, ready to recruit the new unit.
            researchIntro_ = false;
            dlg_ = g_->city(dlgCity_) ? Dlg::City : Dlg::None;
            return;
        }
    }
    dlg_ = Dlg::None;
    researchIntro_ = false;
}

std::string GameScreen::researchEta(int type) const {
    const Player& p = g_->players[static_cast<size_t>(viewer_)];
    const int rpt = g_->researchPerTurn(viewer_);
    if (type >= 0 && p.breakthroughs > 0) return "now";  // a University bought this turn discovers it at once
    if (type < 0 || rpt <= 0) return "";
    const int left = std::max(0, unitKind(type).researchCost() - p.rp);
    const int turns = std::max(1, (left + rpt - 1) / rpt);
    return turns == 1 ? "next turn" : std::to_string(turns) + " turns";
}

// ---------------------------------------------------------------- frame

GameScreen::Action GameScreen::frame(sf::RenderTarget& target, Input& in, float dt) {
    t_ = &target;
    in_ = &in;
    dt_ = dt;
    time_ += dt;
    pending_ = Action::None;
    ui_.begin(target, in);
    const sf::Vector2f sz = ui_.size();
    W_ = sz.x;
    H_ = sz.y;
    layout();
    placeMap();
    if (statusTime_ > 0.f) statusTime_ -= dt;
    if (bannerTime_ > 0.f) bannerTime_ -= dt;
    if (pingTime_ > 0.f) pingTime_ -= dt;
    dlgAtStart_ = dlg_;

    detectTurnStart();
    updateAnims(dt * speedFactor());
    if (anims_.empty()) runAi();
    if (g_->over && anims_.empty() && !gameOverShown_) {
        gameOverShown_ = true;
        deselect();
        dlg_ = Dlg::GameOver;
        recordHallOfFame();
        snd_.play(g_->winner == viewer_ ? Sfx::Victory : Sfx::Defeat);
    }

    const bool modal = dlg_ != Dlg::None;
    ui_.enabled = !modal;
    if (!modal) handleKeys();
    if (reSel_ >= 0 && canCommand()) {
        sel_ = reSel_;
        reSel_ = -1;
    }
    Unit* su = selected();
    if (su && canCommand()) {
        mm_ = g_->moveMap(*su);
        targets_ = g_->attackTargets(*su, mm_);
        squad_ = g_->squad(*su);
        if (reAim_) {
            // A volley has played: the guns still ready aim at the next enemy.
            aiming_ = true;
            volley_ = reAim_ == 2 && squad_.size() >= 2;
            reAim_ = 0;
        }
        if (squad_.size() < 2) volley_ = false;
    } else {
        mm_ = MoveMap{};
        targets_.clear();
        squad_.clear();
        aiming_ = false;
    }
    if (aiming_ && su) computeZone(*su);
    else zone_.clear();

    target.clear(sf::Color(40, 40, 40));
    drawMap();
    drawTopBar();
    drawSide();
    drawStatusBar();
    drawBanner();
    ui_.enabled = true;
    drawDialog();
    ui_.end();
    return pending_;
}

void GameScreen::layout() {
    rTop_ = {{0.f, 0.f}, {W_, kTopH}};
    rStatus_ = {{0.f, H_ - kStatusH}, {W_, kStatusH}};
    rSide_ = {{W_ - kSideW, kTopH}, {kSideW, H_ - kTopH - kStatusH}};
    rMap_ = {{0.f, kTopH}, {W_ - kSideW, H_ - kTopH - kStatusH}};
}

void GameScreen::placeMap() {
    const float sc = ui_.scale;
    const sf::FloatRect real{{rMap_.position.x * sc, rMap_.position.y * sc}, {rMap_.size.x * sc, rMap_.size.y * sc}};
    const float ww = static_cast<float>(g_->map.w) * kT;
    const float wh = static_cast<float>(g_->map.h) * kT;
    float s = std::min((real.size.x - 6.f * sc) / ww, (real.size.y - 6.f * sc) / wh);
    if (s >= 1.f) {
        const float fl = std::floor(s);
        if (fl / s >= 0.95f) s = fl;  // whole numbers keep the pixels crisp when it costs little room
    }
    mapScale_ = std::max(0.2f, s);
    mapOrigin_ = {std::round(real.position.x + (real.size.x - ww * mapScale_) / 2.f),
                  std::round(real.position.y + (real.size.y - wh * mapScale_) / 2.f)};
    const int k = std::clamp(static_cast<int>(std::ceil(mapScale_ - 0.001f)), 1, 3);
    if (k != rtScale_ || !world_) {
        world_ = std::make_unique<sf::RenderTexture>();
        if (!world_->resize({static_cast<unsigned>(ww) * static_cast<unsigned>(k), static_cast<unsigned>(wh) * static_cast<unsigned>(k)})) {
            world_.reset();
            return;
        }
        rtScale_ = k;
    }
}

P GameScreen::tileAtMouse() const {
    if (!rMap_.contains(in_->mouse)) return kNoPos;
    const sf::Vector2f real = in_->mouse * ui_.scale;
    const sf::Vector2f w = (real - mapOrigin_) / mapScale_;
    const P p{static_cast<int>(std::floor(w.x / kT)), static_cast<int>(std::floor(w.y / kT))};
    return g_->map.inBounds(p) ? p : kNoPos;
}

sf::Vector2f GameScreen::tileCenter(P p) const { return at(p) + sf::Vector2f{kT / 2.f, kT / 2.f}; }

float GameScreen::speedFactor() const {
    if (humanTurn() && g_->current == viewer_) return 1.f;
    float f = aiSpeed == 1 ? 2.5f : 1.f;
    if (!anims_.empty() && !anims_.front().focus) f *= 2.2f;  // rivals fighting each other: quicker
    if (in_ && in_->isHeld(K::Space)) f *= 4.f;
    return f;
}

}  // namespace im
