#pragma once
// GameScreen: the map view where a game is played. Turns clicks and keys into Game actions and
// animates what happened. Its code is split over GameScreen*.cpp by concern (see docs/ARCHITECTURE.md).

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ui/Art.hpp"
#include "ai/ComputerPlayer.hpp"
#include "game/Game.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

class GameScreen {
public:
    enum class Action { None, ToMenu, Quit, LoadQuick };

    GameScreen(Ui& ui, Art& art, Sound& sound, std::unique_ptr<Game> game);
    Action frame(sf::RenderTarget& target, Input& in, float dt);
    Game& game() { return *g_; }
    void setStatus(const std::string& s);
    // For screenshots and tests: "city", "research", "help", "menu", "gameover", "select".
    void openDialog(const std::string& which);
    bool busy() const { return !anims_.empty(); }
    // For tests: where tile p appears, in UI units (valid after the first frame).
    sf::Vector2f tileToUi(P p) const {
        const sf::Vector2f c{(static_cast<float>(p.x) + 0.5f) * 32.f, (static_cast<float>(p.y) + 0.5f) * 32.f};
        return (mapOrigin_ + c * mapScale_) / ui_.scale;
    }
    bool dialogOpen() const { return dlg_ != Dlg::None; }
    bool cityOpen() const { return dlg_ == Dlg::City; }
    bool researchOpen() const { return dlg_ == Dlg::Research; }
    sf::Vector2f researchBox(int type) const {
        auto it = researchBoxes_.find(type);
        return it == researchBoxes_.end() ? sf::Vector2f{-1.f, -1.f} : it->second.getCenter();
    }
    // Where the row for unit `uid` was drawn in the open city window (UI units), or {-1,-1}.
    sf::Vector2f cityUnitRow(int uid) const {
        auto it = cityRows_.find(uid);
        return it == cityRows_.end() ? sf::Vector2f{-1.f, -1.f} : it->second.getCenter();
    }
    int selectedId() const { return sel_; }
    // Middle of the unit list in the open city window (UI units), for scrolling it in tests.
    sf::Vector2f cityListCenter() const { return cityList_.getCenter(); }
    // Attack mode: the selected unit's firing range is shown and clicks fire at enemies.
    bool aiming() const { return aiming_; }
    // Attack together: every ready unit of the selected type in its city fires at the clicked enemy.
    bool aimingTogether() const { return aiming_ && volley_; }
    // For tests: how many shells or blows are playing at this moment (a salvo plays several at once).
    int liveAttacks() const;
    // The window shows a crosshair pointer while aiming over the map.
    bool wantsCrosshair() const { return aiming_ && hover_ != kNoPos && dlg_ == Dlg::None; }

    static int aiSpeed;  // 0 normal, 1 fast, 2 instant

private:
    enum class Dlg { None, City, Research, Menu, Help, Handover, GameOver, ConfirmEnd };

    struct Anim {
        Ev kind = Ev::Move;
        int seq = 0;
        int unit = -1;
        int other = -1;
        int player = -1;
        P from = kNoPos;
        P to = kNoPos;
        std::vector<P> path;
        int a = 0;
        int b = 0;
        float t = 0.f;
        float dur = 0.f;
        bool started = false;
        bool hit = false;
        bool countered = false;
        bool ranged = false;   // a gun firing from afar: a shell flies to the target
        float hitAt = 0.16f;   // when the blow lands
        int hpA = 0, hpB = 0;  // attack: HP before it (attacker, defender)
        int batch = 0;         // non-zero: plays together with the next anims of the same batch (a salvo)
        float delay = 0.f;     // in a batch: when this one starts, counted from the batch's start
        bool focus = true;  // involves the viewer: played at full length
    };
    struct Ghost {
        std::shared_ptr<const Unit> u;  // a copy of a unit already gone from the game, still on screen
        int seq = 0;  // shown until the anim with this seq starts
    };
    struct Floater {
        sf::Vector2f pos;  // world pixels
        std::string text;
        sf::Color color;
        float t = 0.f;
    };
    struct Boom {
        sf::Vector2f pos;
        float t = 0.f;
        bool big = false;
    };

    Ui& ui_;
    Art& art_;
    Sound& snd_;
    std::unique_ptr<Game> g_;
    ComputerPlayer ai_;  // plays the computer empires
    sf::RenderTarget* t_ = nullptr;
    Input* in_ = nullptr;
    Action pending_ = Action::None;
    float W_ = 0.f, H_ = 0.f;
    float time_ = 0.f;
    float dt_ = 0.f;

    // layout (UI units) and map placement (screen pixels)
    sf::FloatRect rTop_, rSide_, rMap_, rStatus_;
    sf::Vector2f mapOrigin_;  // screen pixels
    float mapScale_ = 1.f;    // screen pixels per world pixel
    int rtScale_ = 0;
    std::unique_ptr<sf::RenderTexture> world_;
    std::unique_ptr<sf::Text> mapText_;

    // interaction
    int viewer_ = 0;
    int sel_ = -1;
    P hover_ = kNoPos;
    P inspect_ = kNoPos;
    P ping_ = kNoPos;
    float pingTime_ = 0.f;
    MoveMap mm_;
    std::vector<P> targets_;
    bool aiming_ = false;     // attack mode
    bool volley_ = false;     // attack mode with the whole squad (all ready units of this type in the city)
    std::vector<int> squad_;  // the selected unit's squad, itself included
    int reAim_ = 0;           // after a volley: aim again once it has played (1 alone, 2 together)
    int reSel_ = -1;          // after a volley: the unit to select once it has played
    std::vector<char> zone_;  // tiles the selected unit can hit this turn (attack mode)
    std::string hint_;
    std::string status_;
    float statusTime_ = 0.f;
    std::string banner_;
    std::string bannerSub_;
    float bannerTime_ = 0.f;
    int logScroll_ = 0;
    bool disbandArmed_ = false;

    // turn flow
    int lastTurn_ = -1;
    int lastPlayer_ = -1;
    bool gameOverShown_ = false;
    std::string hofNote_;
    float aiPause_ = 0.f;

    // dialogs
    Dlg dlg_ = Dlg::None;
    Dlg dlgAtStart_ = Dlg::None;  // dialog open when the frame began (keys only act on those)
    int dlgCity_ = -1;
    bool researchIntro_ = false;
    std::map<int, sf::FloatRect> cityRows_;  // unit rows in the city window, for tests
    sf::FloatRect cityList_;                 // the unit list box in the city window
    int cityScroll_ = 0;                     // first unit row shown in the city window
    int cityScrollFor_ = -1;                 // the city that scroll position belongs to
    std::map<int, sf::FloatRect> researchBoxes_;  // unit boxes in the research window, for tests  // research window opened right after the first University

    // animation
    std::deque<Anim> anims_;
    int seq_ = 0;
    int batchSeq_ = 0;
    int curSeq_ = 0;
    std::vector<Ghost> ghosts_;
    std::map<int, int> hpOverride_;
    std::map<int, int> ownerOverride_;
    std::map<int, bool> faceLeft_;
    std::vector<Floater> floaters_;
    std::vector<Boom> booms_;
    std::string caption_;  // what the computer player is doing right now, in words

    Player& me() { return g_->players[static_cast<size_t>(viewer_)]; }
    bool humanTurn() const;
    bool canCommand() const;
    void layout();
    void placeMap();
    P tileAtMouse() const;
    sf::Vector2f tileCenter(P p) const;

    void detectTurnStart();
    void drainEvents(bool salvo = false);  // salvo: ranged attacks in this batch play together
    void runAi();
    void updateAnims(float dt);
    void startAnim(Anim& a);
    void stepAttack(Anim& a);
    std::vector<const Anim*> liveAnims() const;  // the anims playing right now
    float speedFactor() const;

    Unit* selected();
    void select(int uid);
    void deselect();
    void selectNext();
    void clickTile(P t);
    void doMove(P t);
    void doAttack(P t);
    void doVolley(P t);
    void setAiming(bool on, bool together = false);
    void computeZone(const Unit& u);
    void requestEndTurn();
    void endTurnNow();
    void quickSave();
    void recordHallOfFame();
    void handleKeys();
    void openCity(int cityId);

    void drawWorld();
    void drawMap();
    void drawTopBar();
    void drawSide();
    void drawStatusBar();
    void drawBanner();
    void drawDialog();
    void dlgCity();
    void dlgResearch();
    void dlgMenu();
    void dlgHelp();
    void dlgHandover();
    void dlgGameOver();
    void dlgConfirmEnd();
    sf::FloatRect centered(float w, float h) const;
    void closeDialog();
    std::string unitLine(int type) const;
    std::string unitLabel(int uid) const;
    std::string researchEta(int type) const;  // "next turn", "3 turns", or "" without a University
    void worldText(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color c, bool center, float outline = 0.f);
};

}  // namespace im
