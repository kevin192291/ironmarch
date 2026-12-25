#pragma once
// MenuScreen: the main menu, the new game options and the Hall of Fame.

#include <string>
#include <vector>

#include "ui/Art.hpp"
#include "game/Game.hpp"
#include "save/HallOfFame.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

class MenuScreen {
public:
    enum class Action { None, NewGame, Continue, LoadQuick, Quit };

    MenuScreen(Ui& ui, Art& art, Sound& sound);
    Action frame(sf::RenderTarget& target, Input& in, float dt);
    // What was chosen for the new game. A random map gets a random size in the range picked.
    GameSettings settings() const;
    std::string mapFile() const;  // the saved map to play on, or "" for a new random one
    bool keepMap() const { return keepMap_; }  // save the new map to the maps folder
    void setMessage(const std::string& m) { message_ = m; }
    void showHallOfFame();

private:
    enum class Panel { Main, NewGame, HallOfFame };

    Ui& ui_;
    Art& art_;
    Sound& snd_;
    MapData bg_;
    float time_ = 0.f;
    Panel panel_ = Panel::Main;
    std::string name_ = "Commander";
    enum class Focus { None, Name, Rivals };
    Focus focus_ = Focus::None;
    int mapSize_ = 0;       // a MapSize
    bool savedMap_ = false;
    bool keepMap_ = true;
    std::vector<std::string> maps_;  // the files in the maps folder
    int mapPick_ = 0;
    int rivals_ = 3;
    int humans_ = 1;
    int diff_ = 1;
    int limit_ = 1;
    int color_ = 0;
    void openNewGame();
    std::vector<HofEntry> hof_;
    std::string message_;
};

}  // namespace im
