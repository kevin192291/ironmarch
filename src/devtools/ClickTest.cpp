// Plays whole turns through mouse clicks only, checking each click did what it should: --clicktest.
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
        for (int id : gs.game().unitsAt(p)) hp += gs.game().unit(id)->hp();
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
        if (!g.player(g.current).human || gs.busy() || gs.dialogOpen()) {
            if (gs.dialogOpen() && !gs.busy() && g.player(g.current).human) in.keys.push_back(sf::Keyboard::Key::Escape);
            step(1);
            continue;
        }
        const int me = g.current;
        // Recruit in every city with the money.
        for (City& c : g.cities)
            if (c.owner() == me && g.recruit(c.id(), g.player(me).money >= 45 && g.canRecruit(c, U_LightTank) ? U_LightTank : U_Infantry))
                ++recruits;
        g.events.clear();
        int uid = -1;
        for (const Unit& u : g.units)
            if (u.owner() == me && g.canAct(u)) {
                uid = u.id();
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
        const std::unique_ptr<Unit> before = g.unit(uid)->clone();  // how it was before the click
        if (std::getenv("IM_TRACE"))
            std::printf("t%d pick %d at %d,%d moved=%d sel=%d busy=%d dlg=%d\n", g.turn, uid, before->pos().x, before->pos().y, before->hasMoved() ? 1 : 0, gs.selectedId(),
                        gs.busy() ? 1 : 0, gs.dialogOpen() ? 1 : 0);
        click(gs.tileToUi(before->pos()));
        if (g.cityAt(before->pos())) {
            // Clicking a city opens the city window; the unit is picked from its list.
            if (!gs.cityOpen()) {
                std::printf("FAIL: clicking the city at %d,%d did not open the city window\n", before->pos().x, before->pos().y);
                ++failures;
            } else {
                ++cityPicks;
                // Big garrisons: scroll the list with the mouse wheel until the unit shows.
                bool scrolled = false;
                for (int i = 0; i < 160 && gs.unitRow(uid).x < 0; ++i) {
                    in.mouse = gs.cityListCenter();
                    in.wheel = i < 80 ? -1.f : 1.f;  // down first, then back up
                    step(1);
                    scrolled = true;
                }
                if (scrolled) ++scrolledPicks;
                click(gs.unitRow(uid));
            }
        }
        if (g.workedMine(*before)) {  // a Truck at work is picked from the window of its mine
            if (!gs.mineOpen()) {
                std::printf("FAIL: clicking the mine at %d,%d did not open its window\n", before->pos().x, before->pos().y);
                ++failures;
            }
            click(gs.unitRow(uid));
        }
        if (gs.selectedId() != uid) {
            std::printf("FAIL: clicking unit %d at %d,%d did not select it (units here %d, city %d, selected %d, dialog %d, ui %.0f,%.0f, row %.0f,%.0f)\n",
                        uid, before->pos().x, before->pos().y, g.countAt(before->pos()), g.cityAt(before->pos()) ? 1 : 0, gs.selectedId(), gs.dialogOpen() ? 1 : 0,
                        gs.tileToUi(before->pos()).x, gs.tileToUi(before->pos()).y, gs.unitRow(uid).x, gs.unitRow(uid).y);
            ++failures;
            g.wait(uid);
            continue;
        }
        const MoveMap mm = g.moveMap(*before);
        const std::vector<P> targets = g.attackTargets(*before, mm);
        P dest = kNoPos;
        bool attack = false;
        if (!targets.empty() && rng.chance(0.7)) {
            dest = targets[static_cast<size_t>(rng.range(0, static_cast<int>(targets.size()) - 1))];
            attack = true;
        } else {
            std::vector<P> opts;
            opts = mm.stops();
            // Prefer unowned cities, sometimes one of our own cities that already holds units, then anywhere.
            for (P p : opts)
                if (const City* c = g.cityAt(p); c && c->owner() != me) dest = p;
            if (dest == kNoPos && rng.chance(0.5))
                for (P p : opts)
                    if (const City* c = g.cityAt(p); c && c->owner() == me && g.countAt(p) > 0) dest = p;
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
        const int cityOwner = destCity ? destCity->owner() : -2;
        // From a city with several of this kind: half the time, all of them attack together (G).
        const std::vector<int> squad = attack ? g.squad(*before) : std::vector<int>{};
        const bool together = squad.size() >= 2 && rng.chance(0.5);
        VolleyResult want;
        if (together) {
            in.keys.push_back(sf::Keyboard::Key::G);
            step(1);
            if (!gs.aimingTogether()) {
                std::printf("FAIL: G did not aim the %zu units at %d,%d together\n", squad.size(), before->pos().x, before->pos().y);
                ++failures;
            }
            want = g.previewVolley(uid, dest);
        } else if (attack && rng.chance(0.5)) {
            // Half the attacks go through attack mode (A, then click the crosshair).
            in.keys.push_back(sf::Keyboard::Key::F);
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
            const bool hit = !target || target->owner() == me || stackHp(dest) < enemyHp;
            if (!hit) {
                std::printf("FAIL: attack from unit %d on %d,%d did nothing\n", uid, dest.x, dest.y);
                ++failures;
            } else ++attacks;
            if (together) {
                // Exactly the units the preview said attacked; the others are still ready.
                int fired = 0;  // units that attacked are done (or were destroyed striking)
                for (int id : squad)
                    if (const Unit* u = g.unit(id); !u || u->isDone()) ++fired;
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
            if (!after || after->pos() != dest) {
                std::printf("FAIL: unit %d was told to go to %d,%d but is at %d,%d\n", uid, dest.x, dest.y, after ? after->pos().x : -1,
                            after ? after->pos().y : -1);
                ++failures;
            } else {
                ++moves;
                if (cityOwner != -2 && cityOwner != me && g.cityAt(dest)->owner() == me) ++claims;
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

}  // namespace im
