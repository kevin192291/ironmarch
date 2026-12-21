#pragma once

#include <string>
#include <vector>

#include "Art.hpp"
#include "Game.hpp"
#include "HallOfFame.hpp"
#include "Sound.hpp"
#include "Ui.hpp"

namespace im {

class MenuScreen {
public:
    enum class Action { None, NewGame, Continue, LoadQuick, Quit };

    MenuScreen(Ui& ui, Art& art, Sound& sound);
    Action frame(sf::RenderTarget& target, Input& in, float dt);
    GameSettings settings() const;
    void setMessage(const std::string& m) { message_ = m; }
    void showHallOfFame();

private:
    enum class Panel { Main, NewGame, HallOfFame };

    Ui& ui_;
    Art& art_;
    Sound& snd_;
    Map bg_;
    std::vector<CitySite> bgCities_;
    float time_ = 0.f;
    Panel panel_ = Panel::Main;
    std::string name_ = "Commander";
    bool nameFocus_ = false;
    int mapSize_ = 1;
    int rivals_ = 3;
    int humans_ = 1;
    int diff_ = 1;
    int limit_ = 1;
    int color_ = 0;
    std::vector<HofEntry> hof_;
    std::string message_;
};

}  // namespace im
