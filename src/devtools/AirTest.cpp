// Checks transports, mines, moving on from a city, and the zoomed map through the screen: --airtest.
#include "devtools/ScreenTests.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "game/Game.hpp"
#include "save/Paths.hpp"
#include "ui/Art.hpp"
#include "ui/GameScreen.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

int runAirTest(const Args& a) {
    using K = sf::Keyboard::Key;
    sf::RenderTexture canvas;
    if (!canvas.resize({1280u, 720u})) return 1;  // a small laptop screen
    Ui ui;
    if (!ui.init(assetDir())) return 1;
    ui.scale = 1.5f;
    Art art;
    if (!art.build()) return 1;
    Sound snd;
    auto game = std::make_unique<Game>();
    GameSettings s;
    s.seed = a.seed;
    s.humanNames = {"Tester"};
    s.humanColors = {0};
    game->newGame(s);
    const City* cap = nullptr;
    for (const City& c : game->cities)
        if (c.owner() == 0 && c.isCapital()) cap = &c;
    const P home = cap->pos();
    // Start with an empty board around the capital, a plane and two units inside it.
    game->units.clear();
    auto place = [&](Game& g, int owner, int type, P p) { return g.units.add(UnitCatalog::instance().create(type, g.nextUnitId++, owner, p)).id(); };
    const int plane = place(*game, 0, U_Galaxy, home);
    const int tank = place(*game, 0, U_LightTank, home);
    const int foot = place(*game, 0, U_Infantry, home);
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
    auto settle = [&] {
        for (int f = 0; f < 600 && gs.busy(); ++f) step(1);
        step(1);
    };
    auto click = [&](sf::Vector2f pos) {
        in.mouse = pos;
        step(1);
        in.pressPos[0] = pos;
        in.released[0] = true;
        step(1);
        settle();
    };
    auto key = [&](K k) {
        in.keys.push_back(k);
        step(1);
        settle();
    };
    auto shot = [&](const char* name) {
        if (const char* dir = std::getenv("IM_SHOTS")) {
            canvas.display();
            (void)canvas.getTexture().copyToImage().saveToFile(std::string(dir) + "/" + name);
        }
    };
    int fails = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++fails;
    };
    step(3);

    // --- load, fly, unload
    click(gs.tileToUi(home));
    shot("air_city.png");
    click(gs.unitRow(plane));
    check(gs.selectedId() == plane, "the C-5 Galaxy is picked from the city window");
    key(K::L);
    check(g.unit(plane)->cargo().size() == 2 && !g.unit(tank) && !g.unit(foot), "L loads both units in the city");
    shot("air_loaded.png");
    P dest = kNoPos;
    const MoveMap mm = g.moveMap(*g.unit(plane));
    for (P p : mm.stops()) {
        if (dest != kNoPos) break;
        if (g.cityAt(p) || manhattan(p, home) < 5 || manhattan(p, home) > 7) continue;
        int land = 0;
        for (P d : kDirs8)
            if (g.map.moveCost(p + d, MC_Tracks) < kImpassable && !g.cityAt(p + d)) ++land;
        if (land >= 6) dest = p;
    }
    click(gs.tileToUi(dest));
    check(g.unit(plane)->pos() == dest && gs.selectedId() == plane, "it flies out and stays selected");
    // Sends whoever is up next to a free tile right beside the plane, by clicks.
    const auto sendOut = [&](int id) {
        const MoveMap ways = g.unloadMap(*g.unit(plane), **std::find_if(g.unit(plane)->cargo().begin(), g.unit(plane)->cargo().end(), [&](const auto& c) { return c->id() == id; }));
        for (P d : kDirs4)
            if (const P p = g.unit(plane)->pos() + d; ways.canStop(p) && !g.cityAt(p) && !g.unitAt(p)) {
                click(gs.tileToUi(p));
                const Unit* u = g.unit(id);
                if (!u || u->pos() != p || u->movesLeft() != u->moves() - ways.costTo(p)) return false;
                // Finished only if what it has left does not pay for any step from there.
                return !u->isDone() || std::none_of(std::begin(kDirs4), std::end(kDirs4), [&](P o) {
                    return g.map.moveCost(p + o, u->moveClass()) <= u->movesLeft() && !g.unitAt(p + o);
                });
            }
        return false;
    };
    key(K::U);
    shot("air_choose.png");
    check(!g.unit(tank) && !g.unit(foot), "U alone puts nobody out");
    const int first = g.unit(plane)->cargo()[0]->id(), second = g.unit(plane)->cargo()[1]->id();
    check(sendOut(first), "a click sends the first one there, with movement left");
    check(sendOut(second), "the next one is up at once, and goes where clicked");
    shot("air_unloaded.png");

    // --- in and out at will, and on until the movement points are used up
    key(K::L);
    check(g.unit(plane) && g.unit(plane)->cargo().size() == 2, "L takes both back aboard after they got off");
    const int left = g.unit(plane)->movesLeft();
    check(left > 0 && gs.selectedId() == plane, "the plane still has movement left");
    P on = kNoPos;
    for (P d : kDirs4)
        if (on == kNoPos && g.moveMap(*g.unit(plane)).canStop(dest + d) && !g.cityAt(dest + d)) on = dest + d;
    click(gs.tileToUi(on));
    check(g.unit(plane)->pos() == on && g.unit(plane)->movesLeft() == left - 1, "loaded, it flies on");
    shot("air_on.png");
    key(K::U);
    for (int i = 0; i < 2; ++i) {
        const auto& cargo = g.unit(plane)->cargo();
        if (!cargo.empty()) (void)sendOut(cargo[0]->id());
    }
    check(g.unit(tank) || g.unit(foot), "and sends them out again");

    // --- a mine: B opens it, a Truck brings in the money
    for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);
    const Mine* mine = nullptr;
    P beside = kNoPos;
    for (const Mine& m : g.mines) {
        if (mine && manhattan(m.pos, home) >= manhattan(mine->pos, home)) continue;
        for (P d : kDirs4)
            if (g.map.moveCost(m.pos + d, MC_Wheels) < kImpassable && !g.unitAt(m.pos + d) && !g.unitAt(m.pos) && !g.cityAt(m.pos + d)) {
                mine = &m;
                beside = m.pos + d;
            }
    }
    if (mine) {
        const int dozer = place(g, 0, U_Bulldozer, beside);
        click(gs.tileToUi(beside));
        shot("mine_closed.png");
        key(K::B);
        check(mine->open && g.unit(dozer)->isDone(), "B opens the mine beside the Bulldozer");
        g.units.remove(dozer);
        const int truck = place(g, 0, U_Truck, beside);
        const int before = g.income(0);
        click(gs.tileToUi(beside));
        click(gs.tileToUi(mine->pos));
        check(g.workedMine(*g.unit(truck)) == mine && g.income(0) == before + mine->yield(), "a Truck driven onto it works it");
        for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);
        step(90);  // let the messages over the map fade
        shot("mine_worked.png");
        // Its window: a factory there, and the Truck picked from the list.
        const auto press = [&](const std::string& label) {
            for (const auto& b : ui.buttons)
                if (b.label == label) return click(b.rect.getCenter());
            check(false, "there is a button " + label);
        };
        click(gs.tileToUi(mine->pos));
        check(gs.mineOpen(), "clicking the mine opens its window");
        g.players[0].money = kMineFactoryCost + 5;
        step(2);
        shot("mine_window.png");
        const int plain = mine->yield();
        press("Build " + std::to_string(kMineFactoryCost));
        check(mine->factory && g.players[0].money == 5 && g.income(0) == before + mine->yieldWithFactory() && mine->yield() > plain,
              "a factory costs 50 and raises the income");
        step(2);
        shot("mine_built.png");
        click(gs.unitRow(truck));
        check(!gs.dialogOpen() && gs.selectedId() == truck, "the Truck is picked from the window");
        for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);
        in.mouse = gs.tileToUi(mine->pos);
        for (int i = 0; i < 5; ++i) {
            in.wheel = 1.f;
            step(1);
        }
        in.mouse = {-100.f, -100.f};
        step(90);
        shot("mine_close.png");
        key(K::Num0);
    } else {
        std::printf("--    no free mine on this map: mines are not checked\n");
    }

    // --- entering a city does not end the move
    const int runner = place(g, 0, U_LightTank, home);
    const City* near = nullptr;
    const MoveMap rm = g.moveMap(*g.unit(runner));
    for (const City& c : g.cities)
        if (c.owner() != 0 && rm.canStop(c.pos()) && rm.costTo(c.pos()) + 2 < g.unit(runner)->moves()) near = &c;
    if (near) {
        for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);
        click(gs.tileToUi(home));
        click(gs.unitRow(runner));
        click(gs.tileToUi(near->pos()));
        check(near->owner() == 0 && gs.selectedId() == runner && g.canAct(*g.unit(runner)), "a unit that claims a city stays selected and can go on");
        shot("air_city_move.png");
    } else {
        std::printf("--    no city within reach on this map: moving on is not checked\n");
    }
    for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);

    // --- zoom and scroll
    const sf::Vector2f spot = gs.tileToUi(home);
    in.mouse = spot;
    step(1);
    for (int i = 0; i < 4; ++i) {
        in.wheel = 1.f;
        step(1);
    }
    check(gs.zoom() > 2.f, "the mouse wheel zooms in");
    const auto held = [&](K k, int frames) {
        in.held[static_cast<size_t>(k)] = true;
        step(frames);
        in.held[static_cast<size_t>(k)] = false;
    };
    held(K::Right, 300);  // to the far corner, so there is room to scroll each way
    held(K::Down, 300);
    const sf::Vector2f p0 = gs.tileToUi({0, 0});
    held(K::Left, 10);
    const sf::Vector2f p1 = gs.tileToUi({0, 0});
    held(K::Up, 10);
    const sf::Vector2f p2 = gs.tileToUi({0, 0});
    held(K::Right, 5);
    held(K::Down, 5);
    const sf::Vector2f p3 = gs.tileToUi({0, 0});
    check(p1.x > p0.x + 20.f && std::abs(p1.y - p0.y) < 1.f, "Left scrolls left");
    check(p2.y > p1.y + 20.f && std::abs(p2.x - p1.x) < 1.f, "Up scrolls up");
    check(p3.x < p2.x - 10.f && p3.y < p2.y - 10.f, "Right and Down scroll back");
    held(K::Left, 600);
    held(K::Up, 600);
    check(gs.tileToUi({0, 0}).x > 0.f && gs.tileToUi({0, 0}).x < 60.f, "scrolling stops at the map's edge");
    // Clicks land on the right tile while zoomed: N brings a unit into view, then click the capital if shown.
    key(K::N);
    const Unit* next = g.unit(gs.selectedId());
    check(next != nullptr, "N selects a unit while zoomed in");
    if (next) {
        const sf::Vector2f at = gs.tileToUi(next->pos());
        check(at.x > 0.f && at.x < 1280.f / 1.5f - 212.f && at.y > 22.f && at.y < 720.f / 1.5f - 18.f, "and scrolls the map to it");
        const int id = next->id();
        const P pos = next->pos();
        shot("air_zoom.png");
        key(K::Escape);
        click(gs.tileToUi(pos));
        check(gs.selectedId() == id || gs.cityOpen(), "clicking its tile while zoomed picks it");
        key(K::Escape);
    }
    if (gs.dialogOpen()) key(K::Escape);

    // --- WASD, and dragging with the mouse
    held(K::D, 60);
    held(K::S, 60);
    const sf::Vector2f k0 = gs.tileToUi({0, 0});
    held(K::A, 10);
    const sf::Vector2f k1 = gs.tileToUi({0, 0});
    held(K::W, 10);
    const sf::Vector2f k2 = gs.tileToUi({0, 0});
    check(k1.x > k0.x + 20.f && std::abs(k1.y - k0.y) < 1.f && k2.y > k1.y + 20.f && std::abs(k2.x - k1.x) < 1.f, "WASD scrolls too");
    // Presses at `from`, moves in steps, and lets go; the button is held all the way.
    const auto drag = [&](size_t button, sf::Vector2f from, sf::Vector2f way) {
        in.mouse = from;
        step(1);
        in.pressPos[button] = from;
        in.pressed[button] = in.down[button] = true;
        step(1);
        for (int i = 1; i <= 4; ++i) {
            in.mouse = from + way * (static_cast<float>(i) / 4.f);
            step(1);
        }
        in.down[button] = false;
        in.released[button] = true;
        step(1);
        settle();
    };
    const sf::Vector2f middle{300.f, 230.f};
    const sf::Vector2f way{-60.f, -40.f};
    for (size_t button : {size_t{0}, size_t{2}}) {
        const sf::Vector2f before = gs.tileToUi({0, 0});
        drag(button, middle, way);
        const sf::Vector2f moved = gs.tileToUi({0, 0}) - before;
        check((moved - way).length() < 2.f, button == 0 ? "the map follows a drag with the left button" : "and with the middle button");
        drag(button, middle + way, -way);
        check((gs.tileToUi({0, 0}) - before).length() < 2.f, "and back");
    }
    // Letting go of the map over a blue tile must not send the selected unit there.
    if (const Unit* u = next ? g.unit(next->id()) : nullptr) {
        key(K::N);
        u = g.unit(gs.selectedId());
        P goal = kNoPos;
        if (u)
            for (P p : g.moveMap(*u).stops())
                if (const sf::Vector2f at = gs.tileToUi(p); !g.cityAt(p) && at.x > 80.f && at.x < 560.f && at.y > 80.f && at.y < 380.f) goal = p;
        check(goal != kNoPos, "a unit is selected with a free tile in view");
        if (goal != kNoPos) {
            const int id = u->id();
            const P was = u->pos();
            drag(0, gs.tileToUi(goal), {24.f, 16.f});
            check(g.unit(id)->pos() == was && gs.selectedId() == id, "a drag gives no orders and keeps the selection");
            drag(0, gs.tileToUi(goal), {2.f, 1.f});
            check(g.unit(id)->pos() == goal, "a click with an unsteady hand still counts");
            for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) key(K::Escape);
        }
    }
    if (gs.dialogOpen()) key(K::Escape);
    key(K::Num0);
    check(gs.zoom() == 1.f, "0 shows the whole map again");
    std::printf(fails ? "AIR TEST FAILED\n" : "AIR TEST OK\n");
    return fails ? 1 : 0;
}

}  // namespace im
