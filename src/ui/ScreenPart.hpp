#pragma once
// ScreenPart: the base of everything the game screen is made of (windows, panels, map modes,
// animations). It gives a part short names for what nearly all of them need.

#include "ui/Art.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

#include <string>

namespace im {

class Game;
class GameScreen;
class Unit;
struct Player;

class ScreenPart {
public:
    explicit ScreenPart(GameScreen& screen);
    virtual ~ScreenPart() = default;
    ScreenPart(const ScreenPart&) = delete;
    ScreenPart& operator=(const ScreenPart&) = delete;

protected:
    Game& game() const;
    int viewer() const;    // the player looking at the screen
    Player& me() const;    // the same, as a Player
    Unit* selected() const;
    Input& input() const;
    float time() const;    // seconds since the screen opened, for things that pulse
    bool humanTurn() const;
    bool canCommand() const;  // may the viewer give orders right now?
    void setStatus(const std::string& text) const;
    void refuse(const std::string& why) const;  // the error sound, and why

    GameScreen& screen_;
    Ui& ui_;
    Art& art_;
    Sound& snd_;
};

}  // namespace im
