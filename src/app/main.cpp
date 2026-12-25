// Ironmarch: an original turn-based strategy game about claiming cities with a modern army.
// main() picks what to run from the command line: the game, or a developer tool.

#include <cstdlib>
#include <filesystem>
#include <string>

#include "app/App.hpp"
#include "app/Args.hpp"
#include "app/DesktopEntry.hpp"
#include "devtools/ScreenTests.hpp"
#include "devtools/SelfTest.hpp"
#include "ui/Art.hpp"

using namespace im;

int main(int argc, char** argv) {
    const Args a = parseArgs(argc, argv);
    if (a.selftest || a.uitest || a.clicktest || a.buytest || a.aimtest || a.airtest || a.basetest || !a.shot.empty()) {
        // Test runs keep their saves and Hall of Fame away from the player's own.
        const std::string dir = (std::filesystem::temp_directory_path() / "ironmarch-test").string();
        setenv("XDG_DATA_HOME", dir.c_str(), 1);
    }
    if (a.selftest) return runSelfTest(a.turns < 0 ? 120 : a.turns, a.seed, a.players, a.mapW, a.mapH, true);
    if (!a.atlas.empty() || a.install) {
        Art art;
        if (!art.build()) return 1;
        if (a.install) return installDesktopEntry(art) ? 0 : 1;
        return art.image.saveToFile(a.atlas) ? 0 : 1;
    }
    if (!a.shot.empty()) return runShot(a);
    if (a.uitest) return runUiTest(a);
    if (a.clicktest) return runClickTest(a);
    if (a.buytest) return runBuyTest(a);
    if (a.aimtest) return runAimTest(a);
    if (a.airtest) return runAirTest(a);
    if (a.basetest) return runBaseTest(a);
    return runApp(a);
}
