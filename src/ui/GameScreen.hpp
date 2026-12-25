#pragma once
// GameScreen: where a game is played. It owns the game and the parts of the screen, runs the frame,
// and keeps what the parts share: who is looking, the selected unit, the active map mode, the open
// window. The parts do the work (see docs/ARCHITECTURE.md):
//
//   MapView          draws the map            MapMode          what a click on the map does
//   MapCamera        zoom and scrolling       UnitOrders       carries out orders
//   AnimationPlayer  plays what happened      Dialog           the windows
//   TopBar, SidePanel, StatusBar

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ai/ComputerPlayer.hpp"
#include "game/Game.hpp"
#include "ui/Art.hpp"
#include "ui/ScreenPart.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"
#include "ui/map/MapCamera.hpp"

namespace im {

class AnimationPlayer;
class Dialog;
class MapMode;
class MapView;
class SidePanel;
class StatusBar;
class TopBar;
class UnitOrders;

class GameScreen {
public:
    enum class Action { None, ToMenu, Quit, LoadQuick };

    // What the selected unit can do now, worked out once a frame.
    struct Reach {
        MoveMap moves;           // where it can go (or the passenger being sent out of it)
        std::vector<P> targets;  // enemies it can attack
        std::vector<int> squad;  // units that would attack together with it, itself included
    };

    GameScreen(Ui& ui, Art& art, Sound& sound, std::unique_ptr<Game> game);
    ~GameScreen();
    Action frame(sf::RenderTarget& target, Input& in, float dt);

    static int aiSpeed;  // 0 normal, 1 fast, 2 instant

    // ---- the game and who is looking
    Game& game() const { return *g_; }
    int viewer() const { return viewer_; }
    Player& me() const { return g_->player(viewer_); }
    bool humanTurn() const;
    bool canCommand() const;  // may the viewer give orders right now?

    // ---- tools and parts
    Ui& ui() const { return ui_; }
    Art& art() const { return art_; }
    Sound& sound() const { return snd_; }
    Input& input() const { return *in_; }
    sf::RenderTarget& target() const { return *t_; }
    float time() const { return time_; }
    MapCamera& camera() { return camera_; }
    AnimationPlayer& animations() { return *animations_; }
    UnitOrders& orders() { return *orders_; }

    // ---- selection
    Unit* selected() const;
    int selectedId() const { return sel_; }
    void select(int uid);
    void deselect();
    void selectNext();
    const Reach& reach() const { return reach_; }
    P hover() const { return hover_; }      // the tile under the mouse, or kNoPos
    void setHover(P p) { hover_ = p; }
    P inspected() const { return inspect_; }  // the tile the side panel describes when the mouse is elsewhere
    void inspect(P p) { inspect_ = p; }

    // ---- map modes
    MapMode& mode() const { return *mode_; }
    void setMode(std::unique_ptr<MapMode> mode);
    template <class M, class... Args>
    void startMode(Args&&... args) {
        setMode(std::make_unique<M>(*this, std::forward<Args>(args)...));
    }
    // Once the animations are done: select this unit, and aim with it if asked.
    enum class ReAim { No, Alone, Together };
    void selectLater(int uid, ReAim aim);

    // ---- windows. open() replaces what is open; openOver() goes back to it when closed.
    template <class D, class... Args>
    void open(Args&&... args) {
        show(std::make_unique<D>(*this, std::forward<Args>(args)...), false);
    }
    template <class D, class... Args>
    void openOver(Args&&... args) {
        show(std::make_unique<D>(*this, std::forward<Args>(args)...), true);
    }
    void openCity(int cityId);
    void openMine(int mineId);
    void closeDialog(const Dialog& dialog);
    Dialog* dialog() const { return dialogs_.empty() ? nullptr : dialogs_.back().get(); }

    // ---- turn flow
    void playEvents(bool salvo = false);  // animates what the last order did. salvo: shells fly together
    void requestEndTurn();                // asks first if units can still act
    void endTurn();
    void foundBase(P tile);
    void quickSave();
    void leave(Action action) { pending_ = action; }

    // ---- telling the player things
    void setStatus(const std::string& s);
    void showBanner(const std::string& title, const std::string& sub, float seconds);
    void ping(P tile);  // flashes a tile, scrolling to it
    P pingTile() const { return pingTime_ > 0.f ? ping_ : kNoPos; }
    float pingTime() const { return pingTime_; }
    const std::string& hallOfFameNote() const { return hofNote_; }

    // ---- for screenshots and tests
    void openDialog(const std::string& which);  // "city", "research", "help", "menu", "gameover", "mine", "select"
    bool busy() const;
    sf::Vector2f tileToUi(P p) const { return camera_.tileToUi(p); }  // valid after the first frame
    float zoom() const { return camera_.zoom(); }
    bool dialogOpen() const { return !dialogs_.empty(); }
    bool isOpen(const std::string& dialogName) const;
    bool cityOpen() const { return isOpen("city"); }
    bool researchOpen() const { return isOpen("research"); }
    sf::Vector2f researchBox(int type) const;
    bool mineOpen() const { return isOpen("mine"); }
    sf::Vector2f unitRow(int uid) const;  // in the list of the open city or mine window
    sf::Vector2f cityListCenter() const;
    bool aiming() const;
    bool aimingTogether() const;
    int liveAttacks() const;        // how many shells or blows are playing at this moment
    bool wantsCrosshair() const;    // the window shows a crosshair pointer while aiming over the map

private:
    void layout();
    void detectTurnStart();
    void startPlacing(const Player& p);
    void runAi();
    void handleKeys();
    void refreshReach();
    void showGameOver();
    void recordHallOfFame();
    void showHome();  // the player's capital, at a comfortable size
    void drawBanner();
    void drawDialog();
    void show(std::unique_ptr<Dialog> dialog, bool keepOthers);
    float speedFactor() const;

    Ui& ui_;
    Art& art_;
    Sound& snd_;
    std::unique_ptr<Game> g_;
    ComputerPlayer ai_;  // plays the computer empires
    sf::RenderTarget* t_ = nullptr;
    Input* in_ = nullptr;
    Action pending_ = Action::None;
    float time_ = 0.f;
    float dt_ = 0.f;

    MapCamera camera_;
    std::unique_ptr<AnimationPlayer> animations_;
    std::unique_ptr<UnitOrders> orders_;
    std::unique_ptr<MapView> mapView_;
    std::unique_ptr<TopBar> topBar_;
    std::unique_ptr<SidePanel> sidePanel_;
    std::unique_ptr<StatusBar> statusBar_;
    sf::FloatRect rTop_, rSide_, rMap_, rStatus_;  // UI units

    int viewer_ = 0;
    int sel_ = -1;
    P hover_ = kNoPos;
    P inspect_ = kNoPos;
    Reach reach_;
    int selectLater_ = -1;
    ReAim reAim_ = ReAim::No;

    std::unique_ptr<MapMode> mode_;
    std::vector<std::unique_ptr<Dialog>> dialogs_;  // the last one is open; closing it goes back to the one before
    const Dialog* dialogAtStart_ = nullptr;         // open when the frame began (keys only act on that one)
    // Parts replaced during this frame. They may be the ones whose code is running, so they live until the next.
    std::vector<std::unique_ptr<ScreenPart>> retired_;

    std::string banner_;
    std::string bannerSub_;
    float bannerTime_ = 0.f;
    P ping_ = kNoPos;
    float pingTime_ = 0.f;

    int lastTurn_ = -1;
    int lastPlayer_ = -1;
    bool gameOverShown_ = false;
    std::string hofNote_;
    float aiPause_ = 0.f;
};

}  // namespace im
