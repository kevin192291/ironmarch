#include "app/Args.hpp"

#include <cstdio>
#include <cstdlib>

namespace im {

Args parseArgs(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string s = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (s == "--selftest") a.selftest = true;
        else if (s == "--uitest") a.uitest = true;
        else if (s == "--clicktest") a.clicktest = true;
        else if (s == "--buytest") a.buytest = true;
        else if (s == "--aimtest") a.aimtest = true;
        else if (s == "--airtest") a.airtest = true;
        else if (s == "--basetest") a.basetest = true;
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
        else if (s == "--install") a.install = true;
        else if (s == "--mute") a.mute = true;
        else if (s == "--help" || s == "-h") {
            std::puts(
                "ironmarch [--scale N] [--mute]\n"
                "  --install                                                      add the game and its icon to the application menu\n"
                "  --selftest [--turns N] [--seed N] [--players N] [--map WxH]   headless AI game + save/load check\n"
                "  --shot file.png [--menu] [--turns N] [--dialog city|research|help|menu|gameover|mine|select]\n"
                "                  [--size WxH] [--scale N] [--seed N]            render a screenshot without a window\n"
                "  --atlas file.png                                               dump the generated sprite atlas\n"
                "  --basetest [--seed N]                                          choose a base on a large map with 40 rivals\n"
                "  --uitest [--turns N] [--seed N] [--humans N] [--aispeed 0-2]   random clicks and keys through the real UI");
            std::exit(0);
        }
    }
    return a;
}

}  // namespace im
