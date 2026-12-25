// Random clicks and keys through the real screens for many frames: --uitest.
#include "devtools/ScreenTests.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ai/ComputerPlayer.hpp"
#include "app/Args.hpp"
#include "game/Game.hpp"
#include "save/Paths.hpp"
#include "save/Save.hpp"
#include "ui/Art.hpp"
#include "ui/GameScreen.hpp"
#include "ui/MenuScreen.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

int runUiTest(const Args& a) {
    sf::RenderTexture canvas;
    if (!canvas.resize({1689u, 950u})) return 1;
    Ui ui;
    if (!ui.init(assetDir())) return 1;
    ui.scale = 2.f;
    Art art;
    if (!art.build()) return 1;
    Sound snd;
    auto game = std::make_unique<Game>();
    GameSettings s;
    s.numPlayers = a.players;
    s.numHumans = a.humans;
    s.mapW = a.mapW;
    s.mapH = a.mapH;
    s.seed = a.seed;
    s.turnLimit = a.turns < 0 ? 40 : a.turns;
    game->newGame(s);
    GameScreen::aiSpeed = a.aiSpeed;
    GameScreen gs(ui, art, snd, std::move(game));
    Rng rng(a.seed + 1);
    Input in;
    using K = sf::Keyboard::Key;
    const K misc[] = {K::Space, K::N, K::C, K::R, K::H, K::Escape, K::Enter, K::Tab, K::F5, K::F1, K::T, K::F, K::G,
                      K::L,     K::U, K::Equal, K::Hyphen, K::Left, K::Right, K::Up, K::Down, K::W, K::A, K::S, K::D};
    constexpr int kMisc = static_cast<int>(std::size(misc));
    const sf::Vector2f size{1689.f / 2.f, 950.f / 2.f};
    long frames = 0;
    for (; frames < 300000 && !gs.game().over; ++frames) {
        in.beginFrame();
        const int r = rng.range(0, 99);
        auto click = [&](float x, float y, int b) {
            in.mouse = {x, y};
            in.pressPos[static_cast<size_t>(b)] = in.mouse;
            in.released[static_cast<size_t>(b)] = true;
        };
        const float mx = static_cast<float>(rng.range(0, static_cast<int>(size.x) - 213));
        const float my = static_cast<float>(rng.range(22, static_cast<int>(size.y) - 19));
        if (r < 6) in.keys.push_back(K::Enter);
        else if (r < 40) click(mx, my, 0);
        else if (r < 44) click(mx, my, 1);
        else if (r < 52) in.keys.push_back(misc[rng.range(0, kMisc - 1)]);
        else if (r < 72)
            click(static_cast<float>(rng.range(0, static_cast<int>(size.x))), static_cast<float>(rng.range(0, static_cast<int>(size.y))), 0);
        else if (r < 75) in.wheel = rng.chance(0.5) ? 1.f : -1.f;
        else in.mouse = {mx, my};
        (void)gs.frame(canvas, in, 0.016f);
        if (frames % 5000 == 0) std::printf("frame %ld turn %d units %zu\n", frames, gs.game().turn, gs.game().units.size());
    }
    const Game& g = gs.game();
    int mine = 0;
    for (const City& c : g.cities)
        if (c.owner() == 0) ++mine;
    std::printf("UI test done: %ld frames, turn %d, over=%d, player 0 cities %d\n", frames, g.turn, g.over ? 1 : 0, mine);
    return 0;
}

// Plays the human side through real mouse clicks: select a unit, click a blue tile or a red enemy,
// and check that the unit really went there. Computer players move with full animations.

}  // namespace im
