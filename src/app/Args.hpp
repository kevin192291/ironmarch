#pragma once
// The command line: what to run (the game, or one of the developer tools) and with what settings.
// "ironmarch --help" lists them.

#include <cstdint>
#include <string>
#include <vector>

#include <SFML/System/Vector2.hpp>

namespace im {

struct Args {
    bool selftest = false;
    bool uitest = false;
    bool clicktest = false;
    bool buytest = false;
    bool aimtest = false;
    bool airtest = false;
    bool basetest = false;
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
    bool install = false;  // put the game in the application menu
    float scale = 0.f;
    bool mute = false;
    int aiSpeed = 2;
    int animFrames = 0;
    int money = -1;                      // --money N: the human player's credits (screenshots)
    std::vector<sf::Vector2f> clicks;  // --click X,Y in UI units, after the dialog opens (screenshots)
};

Args parseArgs(int argc, char** argv);

}  // namespace im
