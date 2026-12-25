#include "ui/ScreenPart.hpp"

#include "ui/GameScreen.hpp"

namespace im {

ScreenPart::ScreenPart(GameScreen& screen) : screen_(screen), ui_(screen.ui()), art_(screen.art()), snd_(screen.sound()) {}

Game& ScreenPart::game() const { return screen_.game(); }
int ScreenPart::viewer() const { return screen_.viewer(); }
Player& ScreenPart::me() const { return screen_.me(); }
Unit* ScreenPart::selected() const { return screen_.selected(); }
Input& ScreenPart::input() const { return screen_.input(); }
float ScreenPart::time() const { return screen_.time(); }
bool ScreenPart::humanTurn() const { return screen_.humanTurn(); }
bool ScreenPart::canCommand() const { return screen_.canCommand(); }
void ScreenPart::setStatus(const std::string& text) const { screen_.setStatus(text); }

void ScreenPart::refuse(const std::string& why) const {
    snd_.play(Sfx::Error, 45.f);
    screen_.setStatus(why);
}

}  // namespace im
