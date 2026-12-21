// Ironmarch: an original turn-based strategy game about claiming cities with a modern army.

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

#include "Ai.hpp"
#include "Art.hpp"
#include "Game.hpp"
#include "GameScreen.hpp"
#include "MenuScreen.hpp"
#include "Paths.hpp"
#include "Save.hpp"
#include "SelfTest.hpp"
#include "Sound.hpp"
#include "Ui.hpp"

using namespace im;

namespace {

struct Args {
    bool selftest = false;
    bool uitest = false;
    bool clicktest = false;
    bool buytest = false;
    bool aimtest = false;
    int humans = 1;
    int turns = -1;
    uint64_t seed = 7;
    int players = 4;
    int mapW = 34;
    int mapH = 22;
    std::string shot;
    std::string dialog;
    bool menuShot = false;
    unsigned shotW = 1689;
    unsigned shotH = 950;
    std::string atlas;
    float scale = 0.f;
    bool mute = false;
    int aiSpeed = 2;
    int animFrames = 0;
    int money = -1;                      // --money N: the human player's credits (screenshots)
    std::vector<sf::Vector2f> clicks;    // --click X,Y in UI units, after the dialog opens (screenshots)  // --anim N: save N frames of the next enemy turn
};

Args parse(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string s = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (s == "--selftest") a.selftest = true;
        else if (s == "--uitest") a.uitest = true;
        else if (s == "--clicktest") a.clicktest = true;
        else if (s == "--buytest") a.buytest = true;
        else if (s == "--aimtest") a.aimtest = true;
        else if (s == "--humans") a.humans = std::atoi(next().c_str());
        else if (s == "--turns") a.turns = std::atoi(next().c_str());
        else if (s == "--seed") a.seed = std::strtoull(next().c_str(), nullptr, 10);
        else if (s == "--players") a.players = std::atoi(next().c_str());
        else if (s == "--map") {
            const std::string v = next();
            std::sscanf(v.c_str(), "%dx%d", &a.mapW, &a.mapH);
        } else if (s == "--shot") a.shot = next();
        else if (s == "--dialog") a.dialog = next();
        else if (s == "--menu") a.menuShot = true;
        else if (s == "--size") {
            const std::string v = next();
            std::sscanf(v.c_str(), "%ux%u", &a.shotW, &a.shotH);
        } else if (s == "--atlas") a.atlas = next();
        else if (s == "--scale") a.scale = static_cast<float>(std::atof(next().c_str()));
        else if (s == "--aispeed") a.aiSpeed = std::atoi(next().c_str());
        else if (s == "--anim") a.animFrames = std::atoi(next().c_str());
        else if (s == "--money") a.money = std::atoi(next().c_str());
        else if (s == "--click") {
            float x = 0.f, y = 0.f;
            const std::string v = next();
            if (std::sscanf(v.c_str(), "%f,%f", &x, &y) == 2) a.clicks.push_back({x, y});
        }
        else if (s == "--mute") a.mute = true;
        else if (s == "--help" || s == "-h") {
            std::puts(
                "ironmarch [--scale N] [--mute]\n"
                "  --selftest [--turns N] [--seed N] [--players N] [--map WxH]   headless AI game + save/load check\n"
                "  --shot file.png [--menu] [--turns N] [--dialog city|research|help|menu|gameover|select]\n"
                "                  [--size WxH] [--scale N] [--seed N]            render a screenshot without a window\n"
                "  --atlas file.png                                               dump the generated sprite atlas\n"
                "  --uitest [--turns N] [--seed N] [--humans N] [--aispeed 0-2]   random clicks and keys through the real UI");
            std::exit(0);
        }
    }
    return a;
}

float autoScale(sf::Vector2u px) {
    // Two screen pixels per UI pixel when the window has room for an 800x450 layout at that size.
    return (px.x / 2u >= 800u && px.y / 2u >= 450u) ? 2.f : 1.f;
}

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
        for (int f = 0; f < 3; ++f) {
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
        game->newGame(s);
        const int turns = a.turns < 0 ? 0 : a.turns;
        for (int t = 0; t < turns && !game->over; ++t)
            for (size_t p = 0; p < game->players.size() && !game->over; ++p) {
                aiPlayTurn(*game, game->current);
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
            while (f < 60 * 600 && (!gs.game().players[static_cast<size_t>(gs.game().current)].human || gs.busy())) {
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
            for (int i = 0; spot == kNoPos && i < g.map.w * g.map.h; ++i)
                if (mm.stop[static_cast<size_t>(i)] && manhattan(g.map.pos(i), u.pos) > best) best = manhattan(g.map.pos(i), u.pos);
            for (int i = 0; spot == kNoPos && i < g.map.w * g.map.h; ++i)
                if (mm.stop[static_cast<size_t>(i)] && manhattan(g.map.pos(i), u.pos) == best) spot = g.map.pos(i);
            if (spot != kNoPos) in.mouse = gs.tileToUi(spot);
        }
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
    const K misc[] = {K::Space, K::N, K::C, K::R, K::H, K::Escape, K::Enter, K::Tab, K::F5, K::F1, K::T, K::A, K::G};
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
        if (c.owner == 0) ++mine;
    std::printf("UI test done: %ld frames, turn %d, over=%d, player 0 cities %d\n", frames, g.turn, g.over ? 1 : 0, mine);
    return 0;
}

// Plays the human side through real mouse clicks: select a unit, click a blue tile or a red enemy,
// and check that the unit really went there. Computer players move with full animations.
int runClickTest(const Args& a) {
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
    s.mapW = a.mapW;
    s.mapH = a.mapH;
    s.seed = a.seed;
    s.turnLimit = a.turns < 0 ? 30 : a.turns;
    game->newGame(s);
    GameScreen::aiSpeed = a.aiSpeed;
    GameScreen gs(ui, art, snd, std::move(game));
    Rng rng(a.seed * 7 + 1);
    Input in;
    in.mouse = {-100.f, -100.f};
    int moves = 0, attacks = 0, claims = 0, failures = 0, recruits = 0, garrisons = 0, cityPicks = 0, aimed = 0, scrolledPicks = 0;
    int volleys = 0, volleyShots = 0;
    auto stackHp = [&](P p) {
        int hp = 0;
        for (int id : gs.game().unitsAt(p)) hp += gs.game().unit(id)->hp;
        return hp;
    };
    long frames = 0;
    auto step = [&](int n = 1) {
        for (int i = 0; i < n; ++i) {
            (void)gs.frame(canvas, in, 1.f / 60.f);
            in.beginFrame();
            ++frames;
        }
    };
    auto click = [&](sf::Vector2f pos) {
        in.beginFrame();
        in.mouse = pos;
        step(1);  // hover first, like a real mouse
        in.mouse = pos;
        in.pressPos[0] = pos;
        in.released[0] = true;
        step(1);
    };
    step(2);  // lay out the screen before computing click positions
    while (!gs.game().over && frames < 2000000) {
        Game& g = gs.game();
        if (!g.players[static_cast<size_t>(g.current)].human || gs.busy() || gs.dialogOpen()) {
            if (gs.dialogOpen() && !gs.busy() && g.players[static_cast<size_t>(g.current)].human) in.keys.push_back(sf::Keyboard::Key::Escape);
            step(1);
            continue;
        }
        const int me = g.current;
        // Recruit in every city with the money.
        for (City& c : g.cities)
            if (c.owner == me && g.recruit(c.id, g.players[static_cast<size_t>(me)].money >= 45 && g.canRecruit(c, U_LightTank) ? U_LightTank : U_Infantry))
                ++recruits;
        g.events.clear();
        int uid = -1;
        for (const Unit& u : g.units)
            if (u.owner == me && g.canAct(u)) {
                uid = u.id;
                break;
            }
        if (uid < 0) {
            in.keys.push_back(sf::Keyboard::Key::Enter);
            step(2);
            continue;
        }
        // After a volley the guns still ready stay selected and aiming: start from a clean slate.
        for (int i = 0; i < 3 && gs.selectedId() >= 0; ++i) {
            in.keys.push_back(sf::Keyboard::Key::Escape);
            step(1);
        }
        const Unit before = *g.unit(uid);
        if (std::getenv("IM_TRACE"))
            std::printf("t%d pick %d at %d,%d moved=%d sel=%d busy=%d dlg=%d\n", g.turn, uid, before.pos.x, before.pos.y, before.moved ? 1 : 0, gs.selectedId(),
                        gs.busy() ? 1 : 0, gs.dialogOpen() ? 1 : 0);
        click(gs.tileToUi(before.pos));
        if (g.cityAt(before.pos)) {
            // Clicking a city opens the city window; the unit is picked from its list.
            if (!gs.cityOpen()) {
                std::printf("FAIL: clicking the city at %d,%d did not open the city window\n", before.pos.x, before.pos.y);
                ++failures;
            } else {
                ++cityPicks;
                // Big garrisons: scroll the list with the mouse wheel until the unit shows.
                bool scrolled = false;
                for (int i = 0; i < 160 && gs.cityUnitRow(uid).x < 0; ++i) {
                    in.mouse = gs.cityListCenter();
                    in.wheel = i < 80 ? -1.f : 1.f;  // down first, then back up
                    step(1);
                    scrolled = true;
                }
                if (scrolled) ++scrolledPicks;
                click(gs.cityUnitRow(uid));
            }
        }
        if (gs.selectedId() != uid) {
            std::printf("FAIL: clicking unit %d at %d,%d did not select it (units here %d, city %d, selected %d, dialog %d, ui %.0f,%.0f, row %.0f,%.0f)\n",
                        uid, before.pos.x, before.pos.y, g.countAt(before.pos), g.cityAt(before.pos) ? 1 : 0, gs.selectedId(), gs.dialogOpen() ? 1 : 0,
                        gs.tileToUi(before.pos).x, gs.tileToUi(before.pos).y, gs.cityUnitRow(uid).x, gs.cityUnitRow(uid).y);
            ++failures;
            g.wait(uid);
            continue;
        }
        const MoveMap mm = g.moveMap(before);
        const std::vector<P> targets = g.attackTargets(before, mm);
        P dest = kNoPos;
        bool attack = false;
        if (!targets.empty() && rng.chance(0.7)) {
            dest = targets[static_cast<size_t>(rng.range(0, static_cast<int>(targets.size()) - 1))];
            attack = true;
        } else {
            std::vector<P> opts;
            for (int i = 0; i < g.map.w * g.map.h; ++i)
                if (mm.stop[static_cast<size_t>(i)]) opts.push_back(g.map.pos(i));
            // Prefer unowned cities, sometimes one of our own cities that already holds units, then anywhere.
            for (P p : opts)
                if (const City* c = g.cityAt(p); c && c->owner != me) dest = p;
            if (dest == kNoPos && rng.chance(0.5))
                for (P p : opts)
                    if (const City* c = g.cityAt(p); c && c->owner == me && g.countAt(p) > 0) dest = p;
            if (dest == kNoPos && !opts.empty()) dest = opts[static_cast<size_t>(rng.range(0, static_cast<int>(opts.size()) - 1))];
        }
        if (dest == kNoPos) {
            in.keys.push_back(sf::Keyboard::Key::Space);
            step(1);
            continue;
        }
        const int enemyHp = attack ? stackHp(dest) : 0;
        const int countBefore = g.countAt(dest);
        const City* destCity = g.cityAt(dest);
        const int cityOwner = destCity ? destCity->owner : -2;
        // From a city with several of this kind: half the time, all of them attack together (G).
        const std::vector<int> squad = attack ? g.squad(before) : std::vector<int>{};
        const bool together = squad.size() >= 2 && rng.chance(0.5);
        VolleyResult want;
        if (together) {
            in.keys.push_back(sf::Keyboard::Key::G);
            step(1);
            if (!gs.aimingTogether()) {
                std::printf("FAIL: G did not aim the %zu units at %d,%d together\n", squad.size(), before.pos.x, before.pos.y);
                ++failures;
            }
            want = g.previewVolley(uid, dest);
        } else if (attack && rng.chance(0.5)) {
            // Half the attacks go through attack mode (A, then click the crosshair).
            in.keys.push_back(sf::Keyboard::Key::A);
            step(1);
            if (!gs.aiming()) {
                std::printf("FAIL: A did not put unit %d in attack mode\n", uid);
                ++failures;
            } else ++aimed;
        }
        click(gs.tileToUi(dest));
        const Unit* after = g.unit(uid);
        if (attack) {
            const Unit* target = g.unitAt(dest);
            const bool hit = !target || target->owner == me || stackHp(dest) < enemyHp;
            if (!hit) {
                std::printf("FAIL: attack from unit %d on %d,%d did nothing\n", uid, dest.x, dest.y);
                ++failures;
            } else ++attacks;
            if (together) {
                // Exactly the units the preview said attacked; the others are still ready.
                int fired = 0;  // units that attacked are done (or were destroyed striking)
                for (int id : squad)
                    if (const Unit* u = g.unit(id); !u || u->done) ++fired;
                if (fired != want.shots || want.shots < 1) {
                    std::printf("FAIL: volley of %zu at %d,%d: preview said %d attacks, %d units have acted\n", squad.size(), dest.x, dest.y, want.shots,
                                fired);
                    ++failures;
                } else {
                    ++volleys;
                    volleyShots += fired;
                }
            }
        } else {
            if (!after || after->pos != dest) {
                std::printf("FAIL: unit %d was told to go to %d,%d but is at %d,%d\n", uid, dest.x, dest.y, after ? after->pos.x : -1,
                            after ? after->pos.y : -1);
                ++failures;
            } else {
                ++moves;
                if (cityOwner != -2 && cityOwner != me && g.cityAt(dest)->owner == me) ++claims;
                if (cityOwner == me && countBefore > 0) {
                    if (g.countAt(dest) != countBefore + 1) {
                        std::printf("FAIL: city %d,%d should hold %d units, holds %d\n", dest.x, dest.y, countBefore + 1, g.countAt(dest));
                        ++failures;
                    } else ++garrisons;
                }
            }
        }
        if (Unit* u = g.unit(uid); u && g.canAct(*u)) {
            in.keys.push_back(sf::Keyboard::Key::Space);  // finish it
            step(1);
            if (g.unit(uid) && g.canAct(*g.unit(uid))) g.wait(uid);
        }
    }
    const Game& g = gs.game();
    std::printf("Click test: turn %d, over=%d (%s), moves %d (into occupied own cities %d), units picked from a city window %d (after scrolling %d), attacks %d (aimed %d, "
                "volleys %d with %d attacks), claims %d, recruits %d, failures %d, %ld frames (%.0f s)\n",
                g.turn, g.over ? 1 : 0, g.overReason.c_str(), moves, garrisons, cityPicks, scrolledPicks, attacks, aimed, volleys, volleyShots, claims, recruits,
                failures, frames, static_cast<double>(frames) / 60.0);
    return failures == 0 ? 0 : 1;
}

// Buying must pay off on the same turn. Through real clicks: open the capital, buy a University,
// pick the Light Tank, recruit one, select it from the city window and drive it out.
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
        if (c.owner == 0 && c.hq) cap = &c;
    const int turn = g.turn;
    click(gs.tileToUi(cap->pos));
    check(gs.cityOpen(), "clicking the capital opens the city window");
    click(button("Build 100"));
    check(cap->has[B_University], "the University is built");
    check(gs.researchOpen(), "the Research window opens to pick the new unit");
    click(gs.researchBox(U_LightTank));
    check(g.players[0].unlocked[U_LightTank], "the Light Tank is unlocked at once");
    check(gs.cityOpen(), "back in the city window");
    const size_t before = g.units.size();
    click(button(std::to_string(unitInfo(U_LightTank).cost)));
    const Unit* tank = g.units.size() > before ? &g.units.back() : nullptr;
    check(tank && tank->type == U_LightTank, "a Light Tank is recruited");
    check(tank && g.canAct(*tank), "the new Light Tank can act this turn");
    const int tid = tank ? tank->id : -1;
    // No limit per turn: keep buying in the same city while the money lasts.
    const int moneyBefore = g.players[0].money;
    const size_t unitsBefore = g.units.size();
    for (int i = 0; i < 7; ++i) click(button(std::to_string(unitInfo(U_Infantry).cost)));
    const int bought = static_cast<int>(g.units.size() - unitsBefore);
    if (bought < 7) {
        std::string why;
        (void)g.canRecruit(*cap, U_Infantry, &why);
        std::printf("     stopped after %d: %s  around the city:", bought, why.c_str());
        for (const P d : kDirs4) {
            const P q = cap->pos + d;
            std::printf(" [%s%s]", g.map.isLand(q) ? "land" : "water", g.unitAt(q) ? ",unit" : "");
        }
        std::printf("\n");
    }
    int outside = 0, ready = 0;
    for (size_t i = unitsBefore; i < g.units.size(); ++i) {
        if (g.units[i].pos != cap->pos) ++outside;
        if (g.canAct(g.units[i])) ++ready;
    }
    check(bought == 7 && g.players[0].money == moneyBefore - 7 * unitInfo(U_Infantry).cost,
          "7 more Infantry bought in the same city on the same turn (" + std::to_string(g.players[0].money) + " credits left)");
    check(ready == bought, "all of them can act at once");
    check(outside == 0, "all of them are inside the city (" + std::to_string(g.countAt(cap->pos)) + " units there now)");
    // The city window's list scrolls: 6 rows show at a time.
    const std::vector<int> list = g.unitsAt(cap->pos);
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
    if (tid >= 0 && g.unit(tid) && g.unit(tid)->pos == cap->pos) {
        click(gs.cityUnitRow(tid));
        check(gs.selectedId() == tid, "picking it in the city window selects it");
        const MoveMap mm = g.moveMap(*g.unit(tid));
        P dest = kNoPos;
        for (int i = 0; i < g.map.w * g.map.h && dest == kNoPos; ++i)
            if (mm.stop[static_cast<size_t>(i)] && !g.cityAt(g.map.pos(i))) dest = g.map.pos(i);
        click(gs.tileToUi(dest));
        check(g.unit(tid) && g.unit(tid)->pos == dest, "it drives out of the city on the same turn");
    }
    check(g.turn == turn && g.current == 0, "all of it happened in one turn");
    std::printf(fails ? "BUY TEST FAILED\n" : "BUY TEST OK\n");
    return fails ? 1 : 0;
}

// Attack mode through real clicks: select an Artillery, press Attack, check the range and the
// crosshair targets, then shell an enemy 5 tiles away. With IM_SHOTS=DIR it saves pictures.
int runAimTest(const Args& a) {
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
    Game& g0 = *game;
    // Stage it: an Artillery, an Infantry and a moved Artillery for player 0; enemies near and far.
    const City* cap = nullptr;
    for (const City& c : g0.cities)
        if (c.owner == 0 && c.hq) cap = &c;
    auto freeLand = [&](P p) { return g0.map.isLand(p) && !g0.cityAt(p) && !g0.unitAt(p); };
    auto place = [&](int owner, int type, P p, bool moved) {
        Unit u;
        u.id = g0.nextUnitId++;
        u.type = type;
        u.owner = owner;
        u.pos = p;
        u.moved = moved;
        g0.units.push_back(u);
        return u.id;
    };
    P gunPos = kNoPos, near = kNoPos, far = kNoPos, inf = kNoPos, moved = kNoPos;
    for (int r = 1; r < 8 && gunPos == kNoPos; ++r)
        for (int i = 0; i < g0.map.w * g0.map.h && gunPos == kNoPos; ++i) {
            const P p = g0.map.pos(i);
            if (manhattan(p, cap->pos) != r || !freeLand(p)) continue;
            // need a free land tile ~5 away in range, one well out of range, and two free neighbours
            P n = kNoPos, f = kNoPos;
            for (int j = 0; j < g0.map.w * g0.map.h; ++j) {
                const P q = g0.map.pos(j);
                if (!freeLand(q)) continue;
                const float d = std::hypot(static_cast<float>(q.x - p.x), static_cast<float>(q.y - p.y));
                if (n == kNoPos && d >= 4.5f && inFireRange(U_Artillery, p, q)) n = q;
                if (f == kNoPos && d >= 8.f && d < 11.f) f = q;
            }
            if (n == kNoPos || f == kNoPos) continue;
            gunPos = p;
            near = n;
            far = f;
        }
    if (gunPos == kNoPos) {
        std::printf("FAIL: no room to stage the test\n");
        return 1;
    }
    for (const P d : kDirs4) {
        const P q = gunPos + d;
        if (!freeLand(q) || q == near) continue;
        if (inf == kNoPos) inf = q;
        else if (moved == kNoPos) moved = q;
    }
    g0.players[0].unlocked[U_Artillery] = true;
    const int gun = place(0, U_Artillery, gunPos, false);
    const int enemyNear = place(1, U_Infantry, near, false);
    const int enemyFar = place(1, U_Infantry, far, false);
    const int foot = inf != kNoPos ? place(0, U_Infantry, inf, false) : -1;
    const int movedGun = moved != kNoPos ? place(0, U_Artillery, moved, true) : -1;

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
    auto press = [&](sf::Vector2f pos) {
        in.mouse = pos;
        step(1);
        in.mouse = pos;
        in.pressPos[0] = pos;
        in.released[0] = true;
        step(1);
    };
    auto click = [&](sf::Vector2f pos) {
        press(pos);
        for (int f = 0; f < 600 && gs.busy(); ++f) step(1);
        step(1);
    };
    auto button = [&](const std::string& label) -> const Ui::ButtonInfo* {
        for (const auto& b : ui.buttons)
            if (b.label == label) return &b;
        return nullptr;
    };
    const char* shotDir = std::getenv("IM_SHOTS");  // folder for pictures of each step, if set
    auto shot = [&](const char* name) {
        if (!shotDir) return;
        canvas.display();
        (void)canvas.getTexture().copyToImage().saveToFile(std::string(shotDir) + "/" + name);
    };
    int fails = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++fails;
    };
    step(3);
    click(gs.tileToUi(gunPos));
    check(gs.selectedId() == gun, "clicking the Artillery selects it");
    const auto* ab = button("Attack (A)");
    check(ab && ab->enabled, "it has an Attack button");
    if (ab) click(ab->rect.getCenter());
    check(gs.aiming(), "Attack puts it in attack mode");
    const MoveMap mm = g.moveMap(*g.unit(gun));
    const std::vector<P> targets = g.attackTargets(*g.unit(gun), mm);
    char buf[160];
    std::snprintf(buf, sizeof buf, "the enemy %.1f tiles away is a target", std::hypot(float(near.x - gunPos.x), float(near.y - gunPos.y)));
    check(std::find(targets.begin(), targets.end(), near) != targets.end(), buf);
    check(std::find(targets.begin(), targets.end(), far) == targets.end(), "the enemy far away is not");
    in.mouse = gs.tileToUi(near);
    step(2);
    check(gs.wantsCrosshair(), "the pointer is a crosshair over the map");
    shot("aim.png");
    const P emptyInRange = [&] {
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            const P q = g.map.pos(i);
            if (q != near && inFireRange(U_Artillery, gunPos, q) && !g.unitAt(q) && !g.cityAt(q)) return q;
        }
        return kNoPos;
    }();
    click(gs.tileToUi(emptyInRange));
    check(gs.aiming() && g.canAct(*g.unit(gun)), "clicking an empty tile in range does not fire, still aiming");
    click(gs.tileToUi(far));
    check(g.unit(enemyFar) && g.unit(enemyFar)->hp == kMaxHp && g.canAct(*g.unit(gun)), "clicking the far enemy does not fire");
    press(gs.tileToUi(near));
    step(12);
    shot("shell.png");
    for (int f = 0; f < 600 && gs.busy(); ++f) step(1);
    step(1);
    const Unit* hit = g.unit(enemyNear);
    check(!hit || hit->hp < kMaxHp, "clicking the near enemy shells it" + std::string(hit ? " (HP " + std::to_string(hit->hp) + ")" : " (destroyed)"));
    check(g.unit(gun) && g.unit(gun)->pos == gunPos && !g.canAct(*g.unit(gun)), "the Artillery stayed put and has finished");
    check(!gs.aiming() && gs.selectedId() < 0, "attack mode ends after firing");
    if (foot >= 0) {
        click(gs.tileToUi(inf));
        in.keys.push_back(sf::Keyboard::Key::A);
        step(2);
        check(gs.selectedId() == foot && gs.aiming(), "the A key puts the Infantry in attack mode");
        shot("aim_infantry.png");
        in.keys.push_back(sf::Keyboard::Key::Escape);
        step(2);
        check(gs.selectedId() == foot && !gs.aiming(), "Esc goes back to moving, the unit stays selected");
    }
    if (movedGun >= 0) {
        // A gun that has moved is finished for the turn: it cannot be picked to fire.
        g.unit(movedGun)->done = true;
        click(gs.tileToUi(moved));
        in.keys.push_back(sf::Keyboard::Key::A);
        step(2);
        check(gs.selectedId() != movedGun && !gs.aiming(), "an Artillery that has moved cannot fire");
    }

    // Attack together: four Artillery in the capital, two enemies in their range.
    if (gs.selectedId() >= 0) {
        in.keys.push_back(sf::Keyboard::Key::Escape);  // (with nothing selected, Esc opens the menu)
        step(2);
    }
    std::vector<int> guns;
    for (int k = 0; k < 4; ++k) guns.push_back(place(0, U_Artillery, cap->pos, false));
    for (int k = 0; k < 2; ++k) place(0, U_Recon, cap->pos, false);  // a second kind: its own button
    P tankPos = kNoPos, footPos = kNoPos;
    for (int i = 0; i < g.map.w * g.map.h; ++i) {
        const P q = g.map.pos(i);
        if (!freeLand(q) || !inFireRange(U_Artillery, cap->pos, q)) continue;
        if (tankPos == kNoPos) tankPos = q;
        else if (footPos == kNoPos && manhattan(q, tankPos) > 1) footPos = q;
    }
    if (tankPos == kNoPos || footPos == kNoPos) {
        std::printf("FAIL: no room to stage the volley test\n");
        return 1;
    }
    const int tank = place(1, U_LightTank, tankPos, false);
    const int foe = place(1, U_Infantry, footPos, false);
    auto ready = [&] {
        int n = 0;
        for (int id : guns)
            if (g.unit(id) && g.canAct(*g.unit(id))) ++n;
        return n;
    };
    auto findButton = [&](const std::string& prefix) -> const Ui::ButtonInfo* {
        for (const auto& b : ui.buttons)
            if (b.label.rfind(prefix, 0) == 0) return &b;
        return nullptr;
    };
    // From the city list: pick one, then G aims all four, A goes back to one, G again to all.
    click(gs.tileToUi(cap->pos));
    check(gs.cityOpen(), "clicking the capital opens it");
    click(gs.cityUnitRow(guns[0]));
    check(std::find(guns.begin(), guns.end(), gs.selectedId()) != guns.end() && !gs.aiming(), "an Artillery picked from the city list");
    const auto* tb = findButton("All 4 fire together");
    check(tb && tb->enabled, "the side panel offers 'All 4 fire together (G)'");
    in.keys.push_back(sf::Keyboard::Key::G);
    step(2);
    check(gs.aimingTogether(), "G aims all four together");
    in.keys.push_back(sf::Keyboard::Key::A);
    step(2);
    check(gs.aiming() && !gs.aimingTogether(), "A switches to aiming with one");
    in.keys.push_back(sf::Keyboard::Key::G);
    step(2);
    check(gs.aimingTogether(), "G switches back to all four");
    in.keys.push_back(sf::Keyboard::Key::Escape);
    in.keys.push_back(sf::Keyboard::Key::Escape);
    step(2);
    check(!gs.aiming() && gs.selectedId() < 0, "Esc twice: not aiming, nothing selected");
    // From the city window's own button.
    click(gs.tileToUi(cap->pos));
    const auto* cb = findButton("All 4 Artillery fire");
    shot("volley_city.png");
    check(cb && cb->enabled, "the city window offers 'All 4 Artillery fire'");
    check(findButton("All 2 Recons attack") != nullptr, "and 'All 2 Recons attack' for the other kind");
    if (cb) click(cb->rect.getCenter());
    check(!gs.cityOpen() && gs.aimingTogether(), "it closes the window and aims all four");
    const int lead = gs.selectedId();
    in.mouse = gs.tileToUi(tankPos);
    step(2);
    shot("volley_aim.png");
    const VolleyResult want = g.previewVolley(lead, tankPos);
    check(want.squad == 4 && want.shots >= 1, "the preview counts 4 guns, " + std::to_string(want.shots) + " shots needed");
    press(gs.tileToUi(tankPos));
    int most = 0;
    for (int f = 0; f < 600 && gs.busy(); ++f) {
        most = std::max(most, gs.liveAttacks());
        if (f == 20) shot("volley_salvo.png");
        step(1);
    }
    step(2);
    check(most >= std::min(2, want.shots), "the shells fly together (" + std::to_string(most) + " at once)");
    check(!g.unit(tank), "the volley destroys the tank");
    check(ready() == 4 - want.shots, std::to_string(want.shots) + " guns fired, as the preview said; " + std::to_string(ready()) + " still ready");
    for (int id : guns)
        if (const Unit* u = g.unit(id)) check(u->pos == cap->pos, "the guns stay in the city");
    if (ready() >= 2) {
        check(gs.aimingTogether(), "the guns still ready aim together again");
        const VolleyResult second = g.previewVolley(gs.selectedId(), footPos);
        click(gs.tileToUi(footPos));
        const Unit* f = g.unit(foe);
        check(!f || f->hp < kMaxHp, "a second volley hits the infantry" + std::string(f ? " (HP " + std::to_string(f->hp) + ")" : " (destroyed)"));
        check(ready() == 4 - want.shots - second.shots, "and only the guns needed fired");
    }
    std::printf(fails ? "AIM TEST FAILED\n" : "AIM TEST OK\n");
    return fails ? 1 : 0;
}

class App {
public:
    explicit App(const Args& a) : args_(a) {}

    int run() {
        if (!ui_.init(assetDir())) {
            std::fprintf(stderr, "Could not load fonts from %s\n", assetDir().c_str());
            return 1;
        }
        if (!art_.build()) {
            std::fprintf(stderr, "Could not build the sprite atlas\n");
            return 1;
        }
        snd_.init(!args_.mute);
        if (args_.scale > 0.f) {
            scale_ = args_.scale;
            userScale_ = true;
        }
        const sf::VideoMode desk = sf::VideoMode::getDesktopMode();
        windowSize_ = {static_cast<unsigned>(static_cast<float>(desk.size.x) * 0.88f),
                       static_cast<unsigned>(static_cast<float>(desk.size.y) * 0.88f)};
        createWindow(false);
        menu_ = std::make_unique<MenuScreen>(ui_, art_, snd_);

        sf::Clock clock;
        while (window_.isOpen()) {
            in_.beginFrame();
            pollEvents();
            if (!window_.isOpen()) break;
            const float dt = std::min(clock.restart().asSeconds(), 0.1f);
            ui_.scale = scale_;
            window_.clear(sf::Color::Black);
            if (game_) handleGameAction(game_->frame(window_, in_, dt));
            else handleMenuAction(menu_->frame(window_, in_, dt));
            updateCursor();
            window_.display();
        }
        return 0;
    }

private:
    Args args_;
    sf::RenderWindow window_;
    Ui ui_;
    Art art_;
    Sound snd_;
    Input in_;
    std::optional<sf::Cursor> crossCursor_, arrowCursor_;
    bool crossOn_ = false;
    std::unique_ptr<MenuScreen> menu_;
    std::unique_ptr<GameScreen> game_;
    float scale_ = 2.f;
    bool userScale_ = false;
    bool fullscreen_ = false;
    sf::Vector2u windowSize_;

    // Crosshair pointer while a unit is aiming over the map.
    void updateCursor() {
        const bool cross = game_ && game_->wantsCrosshair();
        if (cross == crossOn_) return;
        crossOn_ = cross;
        if (!crossCursor_) crossCursor_ = sf::Cursor::createFromSystem(sf::Cursor::Type::Cross);
        if (!arrowCursor_) arrowCursor_ = sf::Cursor::createFromSystem(sf::Cursor::Type::Arrow);
        if (cross && crossCursor_) window_.setMouseCursor(*crossCursor_);
        else if (!cross && arrowCursor_) window_.setMouseCursor(*arrowCursor_);
    }

    void createWindow(bool fullscreen) {
        crossOn_ = false;
        fullscreen_ = fullscreen;
        if (fullscreen) window_.create(sf::VideoMode::getDesktopMode(), "Ironmarch", sf::State::Fullscreen);
        else window_.create(sf::VideoMode(windowSize_), "Ironmarch", sf::Style::Default);
        window_.setFramerateLimit(60);
        window_.setKeyRepeatEnabled(true);
        const sf::IntRect r = art_.unit(U_LightTank, 0);
        sf::Image icon({32, 32}, sf::Color::Transparent);
        for (unsigned y = 0; y < 32; ++y)
            for (unsigned x = 0; x < 32; ++x)
                icon.setPixel({x, y}, art_.image.getPixel({static_cast<unsigned>(r.position.x) + x, static_cast<unsigned>(r.position.y) + y}));
        window_.setIcon(icon.getSize(), icon.getPixelsPtr());
        fitScale(window_.getSize());
    }

    void fitScale(sf::Vector2u size) {
        if (!userScale_) scale_ = autoScale(size);
        // Never let the layout drop below 800x450 UI units: the dialogs need that much room.
        while (scale_ > 1.f && (static_cast<float>(size.x) / scale_ < 800.f || static_cast<float>(size.y) / scale_ < 450.f)) scale_ -= 0.5f;
        scale_ = std::max(1.f, scale_);
        ui_.scale = scale_;
    }

    sf::Vector2f toUi(sf::Vector2i p) const { return {static_cast<float>(p.x) / scale_, static_cast<float>(p.y) / scale_}; }

    static int buttonIndex(sf::Mouse::Button b) {
        if (b == sf::Mouse::Button::Left) return 0;
        if (b == sf::Mouse::Button::Right) return 1;
        if (b == sf::Mouse::Button::Middle) return 2;
        return -1;
    }

    void pollEvents() {
        while (const std::optional ev = window_.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window_.close();
            } else if (const auto* r = ev->getIf<sf::Event::Resized>()) {
                if (!fullscreen_) windowSize_ = r->size;
                fitScale(r->size);
            } else if (const auto* k = ev->getIf<sf::Event::KeyPressed>()) {
                in_.shift = k->shift;
                in_.ctrl = k->control;
                const int ki = static_cast<int>(k->code);
                if (ki >= 0 && ki < 256) in_.held[static_cast<size_t>(ki)] = true;
                if (k->code == sf::Keyboard::Key::F10) {
                    // Cycle the UI size in half steps, as far as the window allows.
                    const sf::Vector2u ws = window_.getSize();
                    const float maxScale =
                        std::max(1.f, std::floor(std::min(static_cast<float>(ws.x) / 800.f, static_cast<float>(ws.y) / 450.f) * 2.f) / 2.f);
                    scale_ = scale_ + 0.5f > maxScale + 0.01f ? 1.f : scale_ + 0.5f;
                    userScale_ = true;
                    fitScale(ws);
                } else if (k->code == sf::Keyboard::Key::F11) {
                    createWindow(!fullscreen_);
                } else {
                    in_.keys.push_back(k->code);
                }
            } else if (const auto* k = ev->getIf<sf::Event::KeyReleased>()) {
                in_.shift = k->shift;
                in_.ctrl = k->control;
                const int ki = static_cast<int>(k->code);
                if (ki >= 0 && ki < 256) in_.held[static_cast<size_t>(ki)] = false;
            } else if (const auto* m = ev->getIf<sf::Event::MouseButtonPressed>()) {
                const int b = buttonIndex(m->button);
                if (b >= 0) {
                    in_.mouse = toUi(m->position);
                    in_.down[static_cast<size_t>(b)] = true;
                    in_.pressed[static_cast<size_t>(b)] = true;
                    in_.pressPos[static_cast<size_t>(b)] = in_.mouse;
                }
            } else if (const auto* m = ev->getIf<sf::Event::MouseButtonReleased>()) {
                const int b = buttonIndex(m->button);
                if (b >= 0) {
                    in_.mouse = toUi(m->position);
                    in_.down[static_cast<size_t>(b)] = false;
                    in_.released[static_cast<size_t>(b)] = true;
                }
            } else if (const auto* m = ev->getIf<sf::Event::MouseMoved>()) {
                in_.mouse = toUi(m->position);
            } else if (const auto* w = ev->getIf<sf::Event::MouseWheelScrolled>()) {
                in_.wheel += w->delta;
            } else if (const auto* te = ev->getIf<sf::Event::TextEntered>()) {
                in_.text.push_back(te->unicode);
            } else if (ev->is<sf::Event::MouseLeft>()) {
                in_.mouse = {-1000.f, -1000.f};
            } else if (ev->is<sf::Event::FocusLost>()) {
                in_.held = {};
                in_.down = {};
            }
        }
    }

    bool loadGame(const std::string& slot) {
        if (!fileExists(savePath(slot))) {
            if (game_) game_->setStatus("There is no saved game yet.");
            else if (menu_) menu_->setMessage("There is no saved game yet.");
            return false;
        }
        auto g = std::make_unique<Game>();
        std::string err;
        if (!loadFromFile(*g, savePath(slot), &err)) {
            if (game_) game_->setStatus("Could not load the game: " + err);
            else if (menu_) menu_->setMessage("Could not load the game: " + err);
            return false;
        }
        game_ = std::make_unique<GameScreen>(ui_, art_, snd_, std::move(g));
        game_->setStatus("Game loaded.");
        return true;
    }

    void handleMenuAction(MenuScreen::Action a) {
        switch (a) {
            case MenuScreen::Action::NewGame: {
                auto g = std::make_unique<Game>();
                g->newGame(menu_->settings());
                game_ = std::make_unique<GameScreen>(ui_, art_, snd_, std::move(g));
                snd_.play(Sfx::Found, 50.f);
                break;
            }
            case MenuScreen::Action::Continue: loadGame("autosave"); break;
            case MenuScreen::Action::LoadQuick: loadGame("quicksave"); break;
            case MenuScreen::Action::Quit: window_.close(); break;
            default: break;
        }
    }

    void handleGameAction(GameScreen::Action a) {
        switch (a) {
            case GameScreen::Action::ToMenu:
                game_.reset();
                menu_ = std::make_unique<MenuScreen>(ui_, art_, snd_);
                break;
            case GameScreen::Action::Quit: window_.close(); break;
            case GameScreen::Action::LoadQuick: loadGame("quicksave"); break;
            default: break;
        }
    }
};

}  // namespace

int main(int argc, char** argv) {
    const Args a = parse(argc, argv);
    if (a.selftest || a.uitest || a.clicktest || a.buytest || a.aimtest || !a.shot.empty()) {
        // Test runs keep their saves and Hall of Fame away from the player's own.
        const std::string dir = (std::filesystem::temp_directory_path() / "ironmarch-test").string();
        setenv("XDG_DATA_HOME", dir.c_str(), 1);
    }
    if (a.selftest) return runSelfTest(a.turns < 0 ? 120 : a.turns, a.seed, a.players, a.mapW, a.mapH, true);
    if (!a.atlas.empty()) {
        Art art;
        if (!art.build()) return 1;
        return art.image.saveToFile(a.atlas) ? 0 : 1;
    }
    if (!a.shot.empty()) return runShot(a);
    if (a.uitest) return runUiTest(a);
    if (a.clicktest) return runClickTest(a);
    if (a.buytest) return runBuyTest(a);
    if (a.aimtest) return runAimTest(a);
    App app(a);
    return app.run();
}
