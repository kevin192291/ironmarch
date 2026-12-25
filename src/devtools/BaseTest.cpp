// Starts a game on a large map with many rivals through the screen: picks a base with the mouse,
// plays into the next turn, and saves and reloads the map as a file: --basetest.
#include "devtools/ScreenTests.hpp"

#include <SFML/Graphics.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include "game/Game.hpp"
#include "save/MapFile.hpp"
#include "save/Paths.hpp"
#include "ui/Art.hpp"
#include "ui/GameScreen.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

int runBaseTest(const Args& a) {
    using K = sf::Keyboard::Key;
    sf::RenderTexture canvas;
    if (!canvas.resize({1689u, 950u})) return 1;
    Ui ui;
    if (!ui.init(assetDir())) return 1;
    ui.scale = 2.f;
    Art art;
    if (!art.build()) return 1;
    Sound snd;
    int fails = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++fails;
    };

    // --- a map goes to a file and comes back the same
    MapData data, back;
    if (!generateMap(data, 400, 260, a.seed)) return 1;
    const std::string path = newMapPath(data.name, data.map.w, data.map.h);
    std::string why;
    check(saveMapFile(data, path) && loadMapFile(back, path, &why) && mapToJson(back) == mapToJson(data), "the map is saved and loads the same " + why);
    check(newMapPath(data.name, data.map.w, data.map.h) != path, "a second map of that name would not overwrite it");
    std::filesystem::remove(path);

    auto game = std::make_unique<Game>();
    GameSettings s;
    s.numPlayers = 41;
    s.chooseBases = true;
    s.seed = a.seed;
    s.humanNames = {"Tester"};
    s.humanColors = {0};
    check(game->newGame(s, back) && game->placing && game->units.empty(), "the game waits for the base");
    GameScreen::aiSpeed = 0;
    GameScreen gs(ui, art, snd, std::move(game));
    Game& g = gs.game();
    Input in;
    auto step = [&](int n = 1) {
        for (int i = 0; i < n; ++i) {
            (void)gs.frame(canvas, in, 1.f / 60.f);
            in.beginFrame();
        }
    };
    auto click = [&](P t) {
        in.mouse = gs.tileToUi(t);
        step();
        in.pressPos[0] = in.mouse;
        in.released[0] = true;
        step();
    };
    auto shot = [&](const char* name) {
        if (const char* dir = std::getenv("IM_SHOTS")) {
            canvas.display();
            (void)canvas.getTexture().copyToImage().saveToFile(std::string(dir) + "/" + name);
        }
    };
    step(2);
    check(gs.zoom() == 1.f, "the whole map is shown to choose from");
    P sea = kNoPos;
    for (int i = 0; i < g.map.size() && sea == kNoPos; ++i)
        if (g.map.at(g.map.pos(i)).terrain == Terrain::Water) sea = g.map.pos(i);
    click(sea);
    check(g.placing, "a base cannot stand on water");
    click(g.cities.front().pos());
    check(g.placing, "nor on another city");
    // Choose somewhere away from the middle, after zooming in on it.
    P spot = kNoPos;
    for (int i = g.map.size() / 3; i < g.map.size() && spot == kNoPos; ++i)
        if (g.canFoundBase(g.map.pos(i))) spot = g.map.pos(i);
    in.mouse = gs.tileToUi(spot);
    step(2);
    shot("base_overview.png");
    for (int i = 0; i < 12; ++i) {
        in.wheel = 1.f;
        step();
    }
    in.mouse = gs.tileToUi(spot);
    step(2);
    shot("base_zoomed.png");
    click(spot);
    const City* home = g.cityAt(spot);
    check(!g.placing && home && home->isCapital() && home->isOwnedBy(0), "clicking the B founds the capital there");
    check(g.players.size() == 41, "all 40 rivals found a place");
    int capitals = 0;
    for (const City& c : g.cities) capitals += c.isCapital() ? 1 : 0;
    check(capitals == 41, "and each has a capital");
    step(3);
    shot("base_founded.png");
    const sf::Vector2f at = gs.tileToUi(spot);
    check(at.x > 0.f && at.x < 1689.f / 2.f - 212.f && at.y > 22.f && at.y < 950.f / 2.f - 18.f && gs.zoom() > 1.f, "the first turn starts at home, zoomed in");

    // --- a whole round of 40 rivals
    in.keys.push_back(K::Enter);
    step();
    in.keys.push_back(K::Enter);
    step();
    int frames = 0;
    for (; frames < 60 * 60 && !(g.turn == 2 && g.current == 0 && !gs.busy()); ++frames) step();
    check(g.turn == 2 && g.current == 0, "40 rivals moved and it is turn 2 (" + std::to_string(frames) + " frames)");
    in.keys.push_back(K::Num0);
    step(2);
    shot("base_round2.png");
    std::printf(fails ? "BASE TEST FAILED\n" : "BASE TEST OK\n");
    return fails ? 1 : 0;
}

}  // namespace im
