#pragma once
// Developer tools that drive the real screens (with SFML, but no window): screenshots and
// scripted play-throughs. Run from the command line; see app/Args.hpp and the README.

#include "app/Args.hpp"

namespace im {

int runShot(const Args& a);       // --shot file.png
int runUiTest(const Args& a);     // --uitest
int runClickTest(const Args& a);  // --clicktest
int runBuyTest(const Args& a);    // --buytest
int runAimTest(const Args& a);    // --aimtest
int runAirTest(const Args& a);    // --airtest
int runBaseTest(const Args& a);   // --basetest

}  // namespace im
