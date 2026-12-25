#include "ui/dialogs/MenuDialog.hpp"

#include "save/Paths.hpp"
#include "ui/GameScreen.hpp"
#include "ui/dialogs/HelpDialog.hpp"

namespace im {

void MenuDialog::draw() {
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(250.f, 262.f), "Game Menu", &close);
    float y = cr.position.y + 6.f;
    auto item = [&](const std::string& label, bool en = true) {
        const bool r = ui_.button({{cr.position.x + 10.f, y}, {cr.size.x - 20.f, 24.f}}, label, en);
        y += 29.f;
        return r;
    };
    if (item("Resume")) close = true;
    if (item("Save game (F5)", !game().over && !screen_.busy())) {
        screen_.quickSave();
        close = true;
    }
    if (item("Load saved game (F9)", fileExists(savePath("quicksave")))) screen_.leave(GameScreen::Action::LoadQuick);
    if (item("How to play")) screen_.open<HelpDialog>();
    ui_.text("Enemy moves:", cr.position.x + 10.f, y + 2.f, 11, pal::Text, Align::Left, true);
    const char* speeds[] = {"Normal", "Fast", "Instant"};
    for (int i = 0; i < 3; ++i)
        if (ui_.button({{cr.position.x + 88.f + static_cast<float>(i) * 50.f, y}, {48.f, 20.f}}, speeds[i], true, GameScreen::aiSpeed == i)) GameScreen::aiSpeed = i;
    y += 29.f;
    if (item("Quit to main menu")) screen_.leave(GameScreen::Action::ToMenu);
    if (item("Exit Ironmarch")) screen_.leave(GameScreen::Action::Quit);
    if (close) dismiss();
}

}  // namespace im
