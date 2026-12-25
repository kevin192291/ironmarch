// GameScreen: the frame, turns, selection and windows. The parts it is made of do the drawing.

#include "ui/GameScreen.hpp"

#include <algorithm>
#include <ctime>

#include "save/HallOfFame.hpp"
#include "save/Paths.hpp"
#include "save/Save.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/UnitOrders.hpp"
#include "ui/animations/AnimationPlayer.hpp"
#include "ui/dialogs/CityDialog.hpp"
#include "ui/dialogs/ConfirmEndDialog.hpp"
#include "ui/dialogs/GameOverDialog.hpp"
#include "ui/dialogs/HandoverDialog.hpp"
#include "ui/dialogs/HelpDialog.hpp"
#include "ui/dialogs/MenuDialog.hpp"
#include "ui/dialogs/MineDialog.hpp"
#include "ui/dialogs/ResearchDialog.hpp"
#include "ui/map/MapView.hpp"
#include "ui/modes/AimMode.hpp"
#include "ui/modes/BaseMode.hpp"
#include "ui/modes/MoveMode.hpp"
#include "ui/panels/SidePanel.hpp"
#include "ui/panels/StatusBar.hpp"
#include "ui/panels/TopBar.hpp"

namespace im {

using namespace screen;

int GameScreen::aiSpeed = 0;

GameScreen::GameScreen(Ui& ui, Art& art, Sound& sound, std::unique_ptr<Game> game)
    : ui_(ui),
      art_(art),
      snd_(sound),
      g_(std::move(game)),
      camera_(ui),
      animations_(std::make_unique<AnimationPlayer>(*this)),
      orders_(std::make_unique<UnitOrders>(*this)),
      mapView_(std::make_unique<MapView>(*this)),
      topBar_(std::make_unique<TopBar>(*this)),
      sidePanel_(std::make_unique<SidePanel>(*this)),
      statusBar_(std::make_unique<StatusBar>(*this)),
      mode_(std::make_unique<MoveMode>(*this)) {
    for (const Player& p : g_->players)
        if (p.human) {
            viewer_ = p.id;
            break;
        }
    if (g_->player(g_->current).human) viewer_ = g_->current;
    g_->events.clear();  // what happened before this screen existed is not replayed
}

GameScreen::~GameScreen() = default;

// ---------------------------------------------------------------- the frame

GameScreen::Action GameScreen::frame(sf::RenderTarget& target, Input& in, float dt) {
    t_ = &target;
    in_ = &in;
    dt_ = dt;
    time_ += dt;
    pending_ = Action::None;
    retired_.clear();
    ui_.begin(target, in);
    layout();
    camera_.place(rMap_, g_->map);
    if (lastTurn_ < 0 && !g_->placing) showHome();
    statusBar_->update(dt);
    if (bannerTime_ > 0.f) bannerTime_ -= dt;
    if (pingTime_ > 0.f) pingTime_ -= dt;
    dialogAtStart_ = dialog();

    detectTurnStart();
    animations_->update(dt * speedFactor());
    if (!busy()) runAi();
    if (g_->over && !busy() && !gameOverShown_) showGameOver();

    ui_.enabled = !dialogOpen();
    if (!dialogOpen()) {
        if (!camera_.handleInput(in, mapView_->isOnMap(in.mouse), dt))
            setStatus("The whole map is in view. Zoom in first (mouse wheel, or the + key), then drag it or scroll.");
        handleKeys();
    }
    refreshReach();

    target.clear(sf::Color(40, 40, 40));
    mapView_->draw(rMap_);
    topBar_->draw(rTop_);
    sidePanel_->draw(rSide_);
    statusBar_->draw(rStatus_, mapView_->hint());
    drawBanner();
    ui_.enabled = true;
    drawDialog();
    ui_.end();
    return pending_;
}

void GameScreen::layout() {
    const sf::Vector2f size = ui_.size();
    const float middle = size.y - kTopH - kStatusH;
    rTop_ = {{0.f, 0.f}, {size.x, kTopH}};
    rStatus_ = {{0.f, size.y - kStatusH}, {size.x, kStatusH}};
    rSide_ = {{size.x - kSideW, kTopH}, {kSideW, middle}};
    rMap_ = {{0.f, kTopH}, {size.x - kSideW, middle}};
}

void GameScreen::refreshReach() {
    if (selectLater_ >= 0 && canCommand()) {
        sel_ = selectLater_;
        selectLater_ = -1;
    }
    const Unit* su = selected();
    if (!su || !canCommand()) {
        reach_ = {};
        if (mode_->endsWhenBusy()) startMode<MoveMode>();
        return;
    }
    if (!mode_->isStillPossible()) startMode<MoveMode>();
    reach_.squad = g_->squad(*su);
    if (reAim_ != ReAim::No) {
        // A volley has played: the guns still ready aim at the next enemy.
        startMode<AimMode>(reAim_ == ReAim::Together);
        reAim_ = ReAim::No;
    }
    reach_.moves = mode_->findMoves(*su);
    reach_.targets = mode_->findTargets(*su, reach_.moves);
    mode_->refresh(*su);
}

void GameScreen::handleKeys() {
    for (K k : in_->keys) {
        switch (k) {
            case K::Enter: requestEndTurn(); break;
            case K::Space: orders_->finish(); break;
            case K::N:
            case K::Tab: selectNext(); break;
            case K::R:
            case K::T: open<ResearchDialog>(); break;
            case K::H:
            case K::F1: open<HelpDialog>(); break;
            case K::C: {
                const Unit* u = selected();
                const P tile = u ? u->pos() : inspect_;
                const City* c = g_->cityAt(tile);
                if (c && c->owner() == viewer_ && humanTurn()) openCity(c->id());
                else if (g_->mineAt(tile)) openMine(g_->map.at(tile).mine);
                break;
            }
            case K::F:
                // F: aim with this unit alone (or stop aiming). G: aim with all of its kind in the city.
                orders_->toggleAim(false);
                break;
            case K::G:
                orders_->toggleAim(true);
                break;
            case K::L: orders_->load(); break;
            case K::U: orders_->nextPassenger(); break;
            case K::B: orders_->openMine(); break;
            case K::Escape:
                if (mode_->cancel()) break;
                if (sel_ >= 0) deselect();
                else open<MenuDialog>();
                break;
            case K::F5: quickSave(); break;
            case K::F9: pending_ = Action::LoadQuick; break;
            case K::M:
                snd_.muted = !snd_.muted;
                setStatus(snd_.muted ? "Sound off." : "Sound on.");
                break;
            default: break;
        }
    }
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

// ---------------------------------------------------------------- turns

bool GameScreen::humanTurn() const { return !g_->over && g_->player(g_->current).human; }

bool GameScreen::canCommand() const { return !g_->placing && humanTurn() && g_->current == viewer_ && !busy() && !dialogOpen(); }

bool GameScreen::busy() const { return animations_->isBusy(); }

void GameScreen::detectTurnStart() {
    if (g_->turn == lastTurn_ && g_->current == lastPlayer_) return;
    lastTurn_ = g_->turn;
    lastPlayer_ = g_->current;
    animations_->clearCaption();
    if (g_->over) return;
    const Player& p = g_->player(g_->current);
    if (!p.human) {
        aiPause_ = aiSpeed == 2 || g_->players.size() > 8 ? 0.f : 0.25f;
        return;
    }
    viewer_ = g_->current;
    deselect();
    if (g_->placing) return startPlacing(p);
    if (camera_.isZoomedIn()) {
        // If none of this player's cities is in view, go to one (hotseat, or loading a game).
        const City* home = nullptr;
        bool inView = false;
        for (const City& c : g_->cities) {
            if (c.owner() != viewer_) continue;
            if (!home || c.isCapital()) home = &c;
            inView = inView || rMap_.contains(tileToUi(c.pos()));
        }
        if (home && !inView) camera_.bringIntoView(home->pos());
    }
    const auto humans = std::count_if(g_->players.begin(), g_->players.end(), [](const Player& o) { return o.human && o.alive; });
    if (humans > 1) open<HandoverDialog>();
    if (!saveToFile(*g_, savePath("autosave"))) setStatus("Autosave failed!");
    showBanner("Turn " + std::to_string(g_->turn), p.empire + ": your move. Income " + plus(g_->income(viewer_)) + " credits.", 2.2f);
    snd_.play(Sfx::Turn, 45.f);
}

void GameScreen::startPlacing(const Player& p) {
    camera_.showAll();
    startMode<BaseMode>();
    showBanner("Choose your base", p.name + " of the " + p.empire + ": click where your capital should stand.", 5.f);
}

void GameScreen::foundBase(P tile) {
    if (!g_->foundBase(tile)) return;
    playEvents();
    statusBar_->hush();  // whatever was wrong with an earlier choice no longer matters
    snd_.play(Sfx::Found, 60.f);
    lastTurn_ = -1;  // the next person's choice, or the first turn, starts now
}

void GameScreen::showHome() {
    P home = kNoPos;
    bool capital = false;
    for (const City& c : g_->cities) {
        if (c.owner() != viewer_ || (home != kNoPos && (capital || !c.isCapital()))) continue;
        home = c.pos();
        capital = c.isCapital();
    }
    camera_.lookAt(home);
}

void GameScreen::runAi() {
    if (g_->over || dialogOpen() || humanTurn()) return;
    if (aiPause_ > 0.f) {
        aiPause_ -= dt_ * speedFactor();
        return;
    }
    // As much as fits in part of a frame. What happens out of the player's sight is not animated,
    // so many empires can move in one go.
    const int budget = g_->players.size() > 8 ? 30 : 12;
    sf::Clock clock;
    while (!busy() && !g_->over && !humanTurn() && clock.getElapsedTime().asMilliseconds() < budget) {
        if (!ai_.step(*g_, g_->current)) {
            g_->endTurn();
            playEvents();
            if (aiSpeed < 2 && g_->players.size() <= 8) break;  // a moment between empires
            continue;
        }
        playEvents();
    }
}

float GameScreen::speedFactor() const {
    if (humanTurn() && g_->current == viewer_) return 1.f;
    float f = aiSpeed == 1 ? 2.5f : 1.f;
    if (!animations_->isAboutViewer()) f *= 2.2f;  // rivals fighting each other: quicker
    if (in_ && in_->isHeld(K::Space)) f *= 4.f;
    return f;
}

void GameScreen::playEvents(bool salvo) { animations_->playEvents(salvo); }

void GameScreen::requestEndTurn() {
    if (!canCommand()) return;
    if (g_->readyUnits(viewer_) > 0) open<ConfirmEndDialog>();
    else endTurn();
}

void GameScreen::endTurn() {
    deselect();
    g_->endTurn();
    playEvents();
}

void GameScreen::showGameOver() {
    gameOverShown_ = true;
    deselect();
    open<GameOverDialog>();
    recordHallOfFame();
    snd_.play(g_->winner == viewer_ ? Sfx::Victory : Sfx::Defeat);
}

void GameScreen::quickSave() {
    if (g_->placing) {
        setStatus("Choose where your base stands first, then you can save.");
        return;
    }
    if (saveToFile(*g_, savePath("quicksave"))) setStatus("Game saved. F9 loads it.");
    else setStatus("Could not save the game!");
}

void GameScreen::recordHallOfFame() {
    const std::time_t now = std::time(nullptr);
    char date[32];
    std::strftime(date, sizeof(date), "%Y-%m-%d", std::localtime(&now));
    const char* diff[] = {"Easy", "Normal", "Hard"};
    for (const Player& p : g_->players) {
        if (!p.human) continue;
        HofEntry e;
        e.score = g_->computeScore(p.id);
        e.name = p.name;
        e.empire = p.empire;
        e.outcome = g_->winner == p.id ? "Victory" : (p.alive ? "Survived" : "Defeated");
        e.turn = std::min(g_->turn, g_->settings.turnLimit > 0 ? g_->settings.turnLimit : g_->turn);
        e.date = date;
        e.details = std::string(diff[static_cast<int>(g_->settings.difficulty)]) + ", " + std::to_string(g_->map.w) + "x" +
                    std::to_string(g_->map.h) + ", " + std::to_string(g_->players.size() - 1) + " rivals";
        const int rank = addToHallOfFame(e);
        if (p.id == viewer_) hofNote_ = rank > 0 ? "Entered the Hall of Fame at rank #" + std::to_string(rank) + "!" : "";
    }
}

// ---------------------------------------------------------------- selection and modes

Unit* GameScreen::selected() const {
    Unit* u = g_->unit(sel_);
    return u && u->owner() == viewer_ ? u : nullptr;
}

void GameScreen::select(int uid) {
    const Unit* u = g_->unit(uid);
    if (!u) return;
    deselect();
    sel_ = uid;
    inspect_ = u->pos();
    snd_.play(Sfx::Select, 40.f);
}

void GameScreen::deselect() {
    sel_ = -1;
    selectLater_ = -1;
    reAim_ = ReAim::No;
    startMode<MoveMode>();
}

void GameScreen::selectLater(int uid, ReAim aim) {
    selectLater_ = uid;
    reAim_ = aim;
}

void GameScreen::selectNext() {
    if (!canCommand()) return;
    std::vector<int> ids;
    for (const Unit* u : g_->units.ownedBy(viewer_))
        if (g_->wantsOrders(*u)) ids.push_back(u->id());
    if (ids.empty())  // then those that could still go on
        for (const Unit* u : g_->units.ownedBy(viewer_))
            if (g_->canAct(*u) && !g_->workedMine(*u)) ids.push_back(u->id());
    if (ids.empty()) {
        setStatus("All your units have acted. Press Enter or click End Turn.");
        deselect();
        return;
    }
    int pick = ids.front();
    for (int id : ids)
        if (id > sel_) {
            pick = id;
            break;
        }
    select(pick);
    camera_.bringIntoView(g_->unit(pick)->pos());
}

void GameScreen::setMode(std::unique_ptr<MapMode> mode) {
    retired_.push_back(std::move(mode_));
    mode_ = std::move(mode);
}

// ---------------------------------------------------------------- windows

void GameScreen::show(std::unique_ptr<Dialog> dialog, bool keepOthers) {
    if (!keepOthers) {
        for (auto& d : dialogs_) retired_.push_back(std::move(d));
        dialogs_.clear();
    }
    dialogs_.push_back(std::move(dialog));
}

void GameScreen::closeDialog(const Dialog& closed) {
    if (dialog() != &closed) return;  // it was replaced by another already
    dialogs_.back()->closing();
    retired_.push_back(std::move(dialogs_.back()));
    dialogs_.pop_back();
}

void GameScreen::openCity(int cityId) {
    open<CityDialog>(cityId);
    snd_.play(Sfx::Click, 40.f);
}

void GameScreen::openMine(int mineId) {
    open<MineDialog>(mineId);
    snd_.play(Sfx::Click, 40.f);
}

void GameScreen::drawDialog() {
    Dialog* top = dialog();
    if (!top) return;
    const bool fresh = top != dialogAtStart_;
    // A window opened by this frame's click must not also take that click: a button under the
    // cursor would fire at once.
    const auto pressed = in_->pressed;
    const auto released = in_->released;
    if (fresh) {
        in_->pressed = {};
        in_->released = {};
    }
    top->setFresh(fresh);
    top->draw();
    if (!fresh && top->closesOnEscape() && in_->hit(K::Escape)) closeDialog(*top);
    if (fresh) {
        in_->pressed = pressed;
        in_->released = released;
    }
}

// ---------------------------------------------------------------- telling the player things

void GameScreen::setStatus(const std::string& s) { statusBar_->say(s); }

void GameScreen::showBanner(const std::string& title, const std::string& sub, float seconds) {
    banner_ = title;
    bannerSub_ = sub;
    bannerTime_ = seconds;
}

void GameScreen::ping(P tile) {
    ping_ = tile;
    pingTime_ = 1.6f;
    camera_.bringIntoView(tile);
}

// ---------------------------------------------------------------- for screenshots and tests

void GameScreen::openDialog(const std::string& which) {
    if (which == "city") {
        for (const City& c : g_->cities)
            if (c.owner() == viewer_) return openCity(c.id());
    }
    if (which == "mine" && !g_->mines.empty()) {
        // One of the viewer's, if they work any.
        int id = 0;
        for (const Unit* u : g_->units.ownedBy(viewer_))
            if (g_->workedMine(*u)) id = g_->map.at(u->pos()).mine;
        return openMine(id);
    }
    if (which == "research") open<ResearchDialog>();
    if (which == "help") open<HelpDialog>();
    if (which == "menu") open<MenuDialog>();
    if (which == "gameover") open<GameOverDialog>();
    if (which != "select") return;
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

bool GameScreen::isOpen(const std::string& name) const { return dialog() && dialog()->name() == name; }
sf::Vector2f GameScreen::researchBox(int type) const { return researchOpen() ? dialog()->rowOf(type) : sf::Vector2f{-1.f, -1.f}; }
sf::Vector2f GameScreen::unitRow(int uid) const { return cityOpen() || mineOpen() ? dialog()->rowOf(uid) : sf::Vector2f{-1.f, -1.f}; }
sf::Vector2f GameScreen::cityListCenter() const { return cityOpen() ? dialog()->listCenter() : sf::Vector2f{-1.f, -1.f}; }
bool GameScreen::aiming() const { return mode_->isAiming(); }
bool GameScreen::aimingTogether() const { return mode_->isAimingTogether(); }
bool GameScreen::wantsCrosshair() const { return aiming() && hover_ != kNoPos && !dialogOpen(); }

int GameScreen::liveAttacks() const {
    const auto live = animations_->live();
    return static_cast<int>(std::count_if(live.begin(), live.end(), [](const Animation* a) { return a->isAttack(); }));
}

}  // namespace im
