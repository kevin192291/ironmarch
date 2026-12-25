# Working on Ironmarch

## What you need

- A C++20 compiler (tested with g++ 13)
- CMake 3.20 or newer, and Ninja
- SFML 3 (Graphics, Audio, Window, System)
- nlohmann-json 3, for map files (Debian/Ubuntu: `sudo apt install nlohmann-json3-dev`)
- GoogleTest for the unit tests (Debian/Ubuntu: `sudo apt install libgtest-dev`). Without it the
  game still builds and the unit tests are skipped.

## Building and running

With Kev-C++, open the folder (`kev path/to/ironmarch`). `ironmarch.kevc` sets it up as a
CMake project that uses its own `CMakeLists.txt`. Build, Run and Debug work as usual, and the
toolbar has three buttons of the project's own:

| Button | What it does |
| --- | --- |
| Tests | Builds the debug configuration and runs every test (`ctest`) |
| Self-test | Plays a 120-turn game between computer players and checks it |
| Sprites | Writes the sprite atlas to `build/sprites.png` and opens it |

From a terminal, the CMake presets use the same folders as Kev-C++:

```sh
cmake --preset debug             # or: release
cmake --build --preset debug
ctest --preset debug             # all tests
./build/debug/ironmarch
```

## Tests

`ctest` runs two kinds:

- **Unit tests** (`tests/`, GoogleTest, under a second): the unit classes, combat, cities and
  buildings, the roster, game rules and saving. Run them alone with
  `./build/debug/tests/ironmarch_tests`, or one group with `--gtest_filter='Combat.*'`.
- **Whole-game checks** through the real program: `selftest` plays a full AI game, checking the
  board after every turn and that a save loads back to the same game; `buytest`, `basetest`, `aimtest`
  and `airtest` click through the City window, choosing a base, attack mode, a transport flight and the zoomed map on a
  screen without a window.

Two longer checks are worth running before a change to the rules or the screen:

```sh
./build/release/ironmarch --clicktest --seed 1   # about 5 minutes: whole turns played by clicking
./build/release/ironmarch --uitest --seed 1      # random clicks and keys
```

Write a unit test with each rule you add or change. `tests/TestHelpers.hpp` sets up a game and
puts units where a test needs them.

### Checking that a refactor changes nothing

Games are deterministic, so a change meant to keep the rules as they are can be checked byte for
byte. Run the self-test with `IM_SAVE_OUT` on the old build and on the new one, and compare:

```sh
for s in 1 2 3 4 5; do IM_SAVE_OUT=/tmp/old_$s.sav ./old/ironmarch --selftest --seed $s; done
for s in 1 2 3 4 5; do IM_SAVE_OUT=/tmp/new_$s.sav ./build/release/ironmarch --selftest --seed $s; done
for s in 1 2 3 4 5; do cmp /tmp/old_$s.sav /tmp/new_$s.sav; done
```

The same works for pictures: `--atlas` and `--shot` write identical PNGs for identical code.

## Code style

- `.clang-format` holds the layout (Kev-C++: Edit, Auto Format, Ctrl+I). Format the code you
  write; some older code was laid out by hand.
- Classes and structs are `PascalCase`, functions and variables `camelCase`, constants `kName`,
  private members end in `_` (`hp_`).
- One class per file for anything someone would look for by name (each unit, building, window, map mode).
- When a new kind of thing needs an `if` or a `switch` in several places, make it a virtual method instead.
- Every header says what it is for in a comment at the top, or just above its class.
- The build has no warnings with `-Wall -Wextra`; keep it that way.
- `src/` is the include root: `#include "game/Game.hpp"`.

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains the classes, and has step-by-step guides to
adding a unit, a building, a window, a map mode or an animation.

## The game stays original

Ironmarch is inspired by late-90s strategy games but copies none of them: no names, units, maps,
art or sound from an existing game. All art and sound are drawn by code; keep it that way.
