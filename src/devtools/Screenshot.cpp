// Renders a screenshot (or a few animation frames) without opening a window: --shot.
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

int runShot(const Args& a) {
    sf::RenderTexture canvas;
    if (!canvas.resize({a.shotW, a.shotH})) return 1;
    Ui ui;
    if (!ui.init(assetDir())) {
        std::puts("font missing");
        return 1;
    }
    ui.scale = a.scale > 0.f ? a.scale : autoScale({a.shotW, a.shotH});
    Art art;
    if (!art.build()) return 1;
    Sound snd;  // never initialised: silent
    Input in;
    in.mouse = {-100.f, -100.f};
    if (a.menuShot) {
        MenuScreen menu(ui, art, snd);
        for (const sf::Vector2f c : a.clicks) {
            in.beginFrame();
            in.mouse = in.pressPos[0] = c;
            in.released[0] = true;
            menu.frame(canvas, in, 0.016f);
        }
        for (int f = 0; f < 3; ++f) {
            in.beginFrame();
            menu.frame(canvas, in, 0.016f);
            canvas.display();
        }
    } else {
        auto game = std::make_unique<Game>();
        GameSettings s;
        s.numPlayers = a.players;
        s.mapW = a.mapW;
        s.mapH = a.mapH;
        s.seed = a.seed;
        s.humanNames = {"Commander"};
        s.humanColors = {0};
        s.chooseBases = a.dialog == "place";
        game->newGame(s);
        const int turns = a.turns < 0 ? 0 : a.turns;
        ComputerPlayer ai;  // plays every empire, the human's too, to reach the turn wanted
        for (int t = 0; t < turns && !game->over; ++t)
            for (size_t p = 0; p < game->players.size() && !game->over; ++p) {
                ai.playTurn(*game, game->current);
                game->endTurn();
            }
        if (a.money >= 0) game->players[0].money = a.money;
        if (a.animFrames != 0 && game->players[static_cast<size_t>(game->current)].human) game->endTurn();
        game->events.clear();
        GameScreen::aiSpeed = a.animFrames != 0 ? 0 : 2;
        GameScreen gs(ui, art, snd, std::move(game));
        if (a.animFrames < 0) {
            // Measure how long the computer players take, in seconds of animation.
            int f = 0;
            while (f < 60 * 600 && (!gs.game().player(gs.game().current).human || gs.busy())) {
                in.beginFrame();
                gs.frame(canvas, in, 1.f / 60.f);
                ++f;
            }
            std::printf("enemy turns took %.1f s\n", static_cast<double>(f) / 60.0);
            return 0;
        }
        if (a.animFrames > 0) {
            // Save every 5th frame (12 a second) while the computer players move.
            const std::string base = a.shot.substr(0, a.shot.rfind('.'));
            for (int f = 0, saved = 0; saved < a.animFrames && f < 20000; ++f) {
                in.beginFrame();
                gs.frame(canvas, in, 1.f / 60.f);
                canvas.display();
                if (f % 5 == 0) {
                    char name[32];
                    std::snprintf(name, sizeof(name), "_%03d.png", saved++);
                    if (!canvas.getTexture().copyToImage().saveToFile(base + name)) return 1;
                }
            }
            return 0;
        }
        gs.frame(canvas, in, 0.016f);
        const bool aim = a.dialog == "aim" || a.dialog == "route";
        if (!a.dialog.empty()) gs.openDialog(aim ? "select" : a.dialog);
        if (aim && gs.selectedId() >= 0) {
            // Point the mouse at an enemy in range ("aim") or at the farthest reachable tile ("route").
            Game& g = gs.game();
            const Unit& u = *g.unit(gs.selectedId());
            const MoveMap mm = g.moveMap(u);
            const std::vector<P> targets = g.attackTargets(u, mm);
            P spot = kNoPos;
            if (a.dialog == "aim" && !targets.empty()) spot = targets.front();
            int best = -1;
            if (spot == kNoPos)
                for (P p : mm.stops())
                    if (manhattan(p, u.pos()) > best) {
                        best = manhattan(p, u.pos());
                        spot = p;
                    }
            if (spot != kNoPos) in.mouse = gs.tileToUi(spot);
        }
        if (a.dialog == "place") in.mouse = gs.tileToUi({a.mapW / 2, a.mapH / 2});
        for (const sf::Vector2f c : a.clicks) {
            in.beginFrame();
            in.mouse = c;
            gs.frame(canvas, in, 0.016f);
            in.beginFrame();
            in.pressPos[0] = c;
            in.released[0] = true;
            gs.frame(canvas, in, 0.016f);
            for (int f = 0; f < 600 && gs.busy(); ++f) {  // let the move finish before the next click
                in.beginFrame();
                gs.frame(canvas, in, 0.016f);
            }
        }
        for (int f = 0; f < 4; ++f) {
            in.beginFrame();
            gs.frame(canvas, in, 0.016f);
            canvas.display();
        }
    }
    canvas.display();
    return canvas.getTexture().copyToImage().saveToFile(a.shot) ? 0 : 1;
}

// Drives the real game screen with random keys and clicks to shake out UI crashes.

}  // namespace im
