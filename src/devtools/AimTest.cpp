// Checks attack mode, ranged fire and attacking together through the screen: --aimtest.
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
        if (c.owner() == 0 && c.isCapital()) cap = &c;
    auto freeLand = [&](P p) { return g0.map.isLand(p) && !g0.cityAt(p) && !g0.unitAt(p); };
    auto place = [&](int owner, int type, P p, bool moved) {
        Unit& u = g0.units.add(UnitCatalog::instance().create(type, g0.nextUnitId++, owner, p));
        if (moved) u.markMoved();
        return u.id();
    };
    P gunPos = kNoPos, near = kNoPos, far = kNoPos, inf = kNoPos, moved = kNoPos;
    for (int r = 1; r < 8 && gunPos == kNoPos; ++r)
        for (int i = 0; i < g0.map.w * g0.map.h && gunPos == kNoPos; ++i) {
            const P p = g0.map.pos(i);
            if (manhattan(p, cap->pos()) != r || !freeLand(p)) continue;
            // need a free land tile ~5 away in range, one well out of range, and two free neighbours
            P n = kNoPos, f = kNoPos;
            for (int j = 0; j < g0.map.w * g0.map.h; ++j) {
                const P q = g0.map.pos(j);
                if (!freeLand(q)) continue;
                const float d = std::hypot(static_cast<float>(q.x - p.x), static_cast<float>(q.y - p.y));
                if (n == kNoPos && d >= 4.5f && unitKind(U_Artillery).canHit(p, q)) n = q;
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
            if (q != near && unitKind(U_Artillery).canHit(gunPos, q) && !g.unitAt(q) && !g.cityAt(q)) return q;
        }
        return kNoPos;
    }();
    click(gs.tileToUi(emptyInRange));
    check(gs.aiming() && g.canAct(*g.unit(gun)), "clicking an empty tile in range does not fire, still aiming");
    click(gs.tileToUi(far));
    check(g.unit(enemyFar) && g.unit(enemyFar)->hp() == kMaxHp && g.canAct(*g.unit(gun)), "clicking the far enemy does not fire");
    press(gs.tileToUi(near));
    step(12);
    shot("shell.png");
    for (int f = 0; f < 600 && gs.busy(); ++f) step(1);
    step(1);
    const Unit* hit = g.unit(enemyNear);
    check(!hit || hit->hp() < kMaxHp, "clicking the near enemy shells it" + std::string(hit ? " (HP " + std::to_string(hit->hp()) + ")" : " (destroyed)"));
    check(g.unit(gun) && g.unit(gun)->pos() == gunPos && !g.canAct(*g.unit(gun)), "the Artillery stayed put and has finished");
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
        g.unit(movedGun)->finish();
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
    for (int k = 0; k < 4; ++k) guns.push_back(place(0, U_Artillery, cap->pos(), false));
    for (int k = 0; k < 2; ++k) place(0, U_Recon, cap->pos(), false);  // a second kind: its own button
    P tankPos = kNoPos, footPos = kNoPos;
    for (int i = 0; i < g.map.w * g.map.h; ++i) {
        const P q = g.map.pos(i);
        if (!freeLand(q) || !unitKind(U_Artillery).canHit(cap->pos(), q)) continue;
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
    click(gs.tileToUi(cap->pos()));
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
    click(gs.tileToUi(cap->pos()));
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
        if (const Unit* u = g.unit(id)) check(u->pos() == cap->pos(), "the guns stay in the city");
    if (ready() >= 2) {
        check(gs.aimingTogether(), "the guns still ready aim together again");
        const VolleyResult second = g.previewVolley(gs.selectedId(), footPos);
        click(gs.tileToUi(footPos));
        const Unit* f = g.unit(foe);
        check(!f || f->hp() < kMaxHp, "a second volley hits the infantry" + std::string(f ? " (HP " + std::to_string(f->hp()) + ")" : " (destroyed)"));
        check(ready() == 4 - want.shots - second.shots, "and only the guns needed fired");
    }
    std::printf(fails ? "AIM TEST FAILED\n" : "AIM TEST OK\n");
    return fails ? 1 : 0;
}

}  // namespace im
