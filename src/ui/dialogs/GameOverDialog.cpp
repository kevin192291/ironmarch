#include "ui/dialogs/GameOverDialog.hpp"

#include <algorithm>
#include <vector>

#include "ui/GameScreen.hpp"

namespace im {

void GameOverDialog::draw() {
    Game& g = game();
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(480.f, 320.f), "The game is over", &close);
    const bool won = g.winner == viewer();
    const std::string head = won ? "Victory!" : (me().alive ? "The game has ended" : "Defeat");
    ui_.text(head, cr.position.x + cr.size.x / 2.f, cr.position.y + 4.f, 24, won ? pal::Good : pal::Bad, Align::Center, true);
    ui_.text(g.overReason, cr.position.x + cr.size.x / 2.f, cr.position.y + 36.f, 12, pal::Text, Align::Center);
    std::vector<const Player*> order;
    std::vector<int> score(g.players.size());
    for (const Player& p : g.players) {
        order.push_back(&p);
        score[static_cast<size_t>(p.id)] = g.computeScore(p.id);
    }
    std::stable_sort(order.begin(), order.end(), [&](const Player* a, const Player* b) { return score[static_cast<size_t>(a->id)] > score[static_cast<size_t>(b->id)]; });
    // The best that fit, always with this player among them.
    constexpr size_t kRows = 9;
    std::string rank;
    if (order.size() > kRows) {
        const auto mine = std::find(order.begin(), order.end(), &me());
        rank = "You came " + std::to_string(mine - order.begin() + 1) + " of " + std::to_string(order.size()) + ".";
        if (static_cast<size_t>(mine - order.begin()) >= kRows) order[kRows - 1] = *mine;
        order.resize(kRows);
    }
    float y = cr.position.y + 60.f;
    ui_.text("Empire", cr.position.x + 30.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Leader", cr.position.x + 180.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Score", cr.position.x + 380.f, y, 11, pal::Text, Align::Right, true);
    ui_.text("Status", cr.position.x + 392.f, y, 11, pal::Text, Align::Left, true);
    y += 16.f;
    for (const Player* p : order) {
        ui_.rect({{cr.position.x + 12.f, y + 2.f}, {12.f, 12.f}}, kPlayerColors[p->color]);
        ui_.text(p->empire, cr.position.x + 30.f, y, 12, pal::Text, Align::Left, p->id == viewer());
        ui_.text(p->name, cr.position.x + 180.f, y, 12);
        ui_.text(std::to_string(score[static_cast<size_t>(p->id)]), cr.position.x + 380.f, y, 12, pal::Text, Align::Right, true);
        ui_.text(g.winner == p->id ? "Winner" : (p->alive ? "Alive" : "Fallen"), cr.position.x + 392.f, y, 12,
                 g.winner == p->id ? pal::Good : (p->alive ? pal::Text : pal::Bad));
        y += 16.f;
    }
    if (!screen_.hallOfFameNote().empty() || !rank.empty())
        ui_.text(rank + (rank.empty() || screen_.hallOfFameNote().empty() ? "" : "  ") + screen_.hallOfFameNote(), cr.position.x + cr.size.x / 2.f, cr.position.y + cr.size.y - 50.f, 12, pal::Good, Align::Center, true);
    const float by = cr.position.y + cr.size.y - 26.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {120.f, 22.f}}, "View the map")) close = true;
    if (ui_.button({{cr.position.x + cr.size.x - 130.f, by}, {120.f, 22.f}}, "Main menu")) screen_.leave(GameScreen::Action::ToMenu);
    if (close) dismiss();
}

}  // namespace im
