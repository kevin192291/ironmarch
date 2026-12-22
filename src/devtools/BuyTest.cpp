// Checks buying units through the City window: --buytest.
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

int runBuyTest(const Args& a) {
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
    s.seed = a.seed;
    s.humanNames = {"Tester"};
    s.humanColors = {0};
    game->newGame(s);
    game->players[0].money = 300;
    GameScreen gs(ui, art, snd, std::move(game));
    Game& g = gs.game();
    Input in;
    in.mouse = {-100.f, -100.f};
    auto step = [&](int n) {
        for (int i = 0; i < n; ++i) {
            (void)gs.frame(canvas, in, 1.f / 60.f);
            in.beginFrame();
        }
    };
    auto click = [&](sf::Vector2f pos) {
        in.mouse = pos;
        step(1);
        in.mouse = pos;
        in.pressPos[0] = pos;
        in.released[0] = true;
        step(1);
        for (int f = 0; f < 600 && gs.busy(); ++f) step(1);
        step(1);  // draw whatever window the click opened
    };
    auto button = [&](const std::string& label) -> sf::Vector2f {
        for (const auto& b : ui.buttons)
            if (b.label == label && b.enabled) return b.rect.getCenter();
        return {-1.f, -1.f};
    };
    int fails = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++fails;
    };
    step(3);
    const City* cap = nullptr;
    for (const City& c : g.cities)
        if (c.owner() == 0 && c.isCapital()) cap = &c;
    const int turn = g.turn;
    click(gs.tileToUi(cap->pos()));
    check(gs.cityOpen(), "clicking the capital opens the city window");
    click(button("Build 100"));
    check(cap->has(B_University), "the University is built");
    check(gs.researchOpen(), "the Research window opens to pick the new unit");
    click(gs.researchBox(U_LightTank));
    check(g.players[0].unlocked[U_LightTank], "the Light Tank is unlocked at once");
    check(gs.cityOpen(), "back in the city window");
    const size_t before = g.units.size();
    click(button(std::to_string(unitKind(U_LightTank).cost())));
    const Unit* tank = g.units.size() > before ? &g.units.back() : nullptr;
    check(tank && tank->type() == U_LightTank, "a Light Tank is recruited");
    check(tank && g.canAct(*tank), "the new Light Tank can act this turn");
    const int tid = tank ? tank->id() : -1;
    // No limit per turn: keep buying in the same city while the money lasts.
    const int moneyBefore = g.players[0].money;
    const size_t unitsBefore = g.units.size();
    for (int i = 0; i < 7; ++i) click(button(std::to_string(unitKind(U_Infantry).cost())));
    const int bought = static_cast<int>(g.units.size() - unitsBefore);
    if (bought < 7) {
        std::string why;
        (void)g.canRecruit(*cap, U_Infantry, &why);
        std::printf("     stopped after %d: %s  around the city:", bought, why.c_str());
        for (const P d : kDirs4) {
            const P q = cap->pos() + d;
            std::printf(" [%s%s]", g.map.isLand(q) ? "land" : "water", g.unitAt(q) ? ",unit" : "");
        }
        std::printf("\n");
    }
    int outside = 0, ready = 0;
    for (size_t i = unitsBefore; i < g.units.size(); ++i) {
        if (g.units[i].pos() != cap->pos()) ++outside;
        if (g.canAct(g.units[i])) ++ready;
    }
    check(bought == 7 && g.players[0].money == moneyBefore - 7 * unitKind(U_Infantry).cost(),
          "7 more Infantry bought in the same city on the same turn (" + std::to_string(g.players[0].money) + " credits left)");
    check(ready == bought, "all of them can act at once");
    check(outside == 0, "all of them are inside the city (" + std::to_string(g.countAt(cap->pos())) + " units there now)");
    // The city window's list scrolls: 6 rows show at a time.
    const std::vector<int> list = g.unitsAt(cap->pos());
    const int last = list.back();
    check(gs.cityOpen() && list.size() > 6 && gs.cityUnitRow(list.front()).x >= 0 && gs.cityUnitRow(last).x < 0,
          "the city window lists the first 6 units, the rest are below");
    int scrolls = 0;
    click(button("Scroll down"));
    ++scrolls;
    if (const char* dir = std::getenv("IM_SHOTS")) {  // a picture of the scrolled list, if asked
        canvas.display();
        (void)canvas.getTexture().copyToImage().saveToFile(std::string(dir) + "/city_list.png");
    }
    for (; scrolls < 40 && gs.cityUnitRow(last).x < 0; ++scrolls) click(button("Scroll down"));
    check(gs.cityUnitRow(last).x >= 0 && gs.cityUnitRow(list.front()).x < 0,
          "the scroll bar's down arrow brings the last unit into view (" + std::to_string(scrolls) + " clicks)");
    for (int i = 0; i < 40 && gs.cityUnitRow(list.front()).x < 0; ++i) {
        in.mouse = gs.cityListCenter();
        in.wheel = 1.f;
        step(1);
    }
    check(gs.cityUnitRow(list.front()).x >= 0, "the mouse wheel scrolls back up");
    if (tid >= 0 && g.unit(tid) && g.unit(tid)->pos() == cap->pos()) {
        click(gs.cityUnitRow(tid));
        check(gs.selectedId() == tid, "picking it in the city window selects it");
        const MoveMap mm = g.moveMap(*g.unit(tid));
        P dest = kNoPos;
        for (int i = 0; i < g.map.w * g.map.h && dest == kNoPos; ++i)
            if (mm.stop[static_cast<size_t>(i)] && !g.cityAt(g.map.pos(i))) dest = g.map.pos(i);
        click(gs.tileToUi(dest));
        check(g.unit(tid) && g.unit(tid)->pos() == dest, "it drives out of the city on the same turn");
    }
    check(g.turn == turn && g.current == 0, "all of it happened in one turn");
    std::printf(fails ? "BUY TEST FAILED\n" : "BUY TEST OK\n");
    return fails ? 1 : 0;
}

// Attack mode through real clicks: select an Artillery, press Attack, check the range and the
// crosshair targets, then shell an enemy 5 tiles away. With IM_SHOTS=DIR it saves pictures.

}  // namespace im
