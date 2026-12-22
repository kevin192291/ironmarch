# Ironmarch architecture

This is the map of the code: what lives where, how the classes fit together, and the steps for
the changes people make most often (a new unit, a new building).

## Two layers

The build makes two things (see `CMakeLists.txt`):

- **`ironmarch_core`**, a static library holding the rules of the game: the map, units, cities,
  combat, research, the computer players and the save format. It does not include SFML, so it
  builds and runs without a display, and the unit tests link against it alone.
- **`ironmarch`**, the program. It adds the window, screens, sprites and sound (SFML 3), plus the
  developer tools that drive the real screens (`--shot`, `--clicktest`, ...).

The rules never call the screen. The screen calls the rules' action methods (`Game::move`,
`Game::attack`, `Game::recruit`, ...) and reads `Game::events`, the list of what happened, to
animate it.

## Folders

| Folder | Layer | What is in it |
| --- | --- | --- |
| `src/core` | core | `P` (a tile position) and distances, the seeded `Rng`, shared constants |
| `src/world` | core | `Terrain` (defence and movement costs), `Map` and the map generator |
| `src/actors` | core | `Actor`, the base class of everything that stands on the map |
| `src/actors/units` | core | `IUnit`, `Unit` and its subclasses, `UnitCatalog`, `UnitRoster` |
| `src/actors/units/types` | core | One class per kind of unit: `Infantry`, `Artillery`, ... |
| `src/actors/city` | core | `City`, `Building`, `BuildingCatalog` |
| `src/actors/city/buildings` | core | One class per building: `Factory`, `Bank`, ... |
| `src/art` | core | `Canvas` (a pixel grid with shapes) and the pieces unit sprites are drawn from |
| `src/game` | core | `Game` (the board and the rules), `Player`, the combat formula |
| `src/ai` | core | `ComputerPlayer`, the AI |
| `src/save` | both | The save format (core); the data folder and Hall of Fame (program) |
| `src/devtools` | both | `SelfTest` (core); the screen-driving test tools (program) |
| `src/ui` | program | Widgets, the sprite atlas, sound, the menu and the game screen |
| `src/app` | program | `main`, command-line options, the `App` that owns the window |
| `tests` | tests | GoogleTest unit tests of the core |

Includes are written from `src/`: `#include "actors/units/Unit.hpp"`.

## Actors

```
Actor                          id, owner, position, name()
 ├─ City                       size, buildings, tax, research, defence, healing
 └─ Unit  (+ IUnit)            health, moved/done this turn, kills
     ├─ FootSoldier            not a vehicle; no Factory needed
     │   ├─ Infantry
     │   └─ Bazooka            overrides attackAgainst(): +60% against vehicles
     └─ Vehicle                a vehicle; needs a Factory
         ├─ Recon
         ├─ LightTank
         ├─ BattleTank
         ├─ HeavyTank
         └─ Gun                fires 2+ tiles away, round area; no move-and-fire; no strike-back
             ├─ Artillery      range 2 to 6
             └─ RocketLauncher range 3 to 8
```

**`IUnit`** (`src/actors/units/IUnit.hpp`) is the interface: the questions the rules, the AI and
the screen ask a unit. What kind it is (`type()`, `stats()`, `isVehicle()`, `needsFactory()`,
`isRanged()`), how it fights (`canHit()`, `attackAgainst()`, `canStrikeBack()`,
`canFireAfterMoving()`) and how it looks (`paint()`).

**`Unit`** is the abstract base class. It implements the common case of each question (hit the
four tiles beside you at full strength, strike back at anyone beside you) and keeps the state that
changes during a game. That state is private; it changes through `takeDamage()`, `heal()`,
`markMoved()`, `finish()`, `readyForTurn()` and `addKill()`.

**Each concrete class** (`src/actors/units/types/`) holds its kind's numbers in `stats()` and
draws its sprite in `paint()`. A class overrides behaviour only where its kind differs: `Gun`
changes `canHit()`, `Bazooka` changes `attackAgainst()`.

**`UnitCatalog`** holds one prototype object per `UnitType`. Code that needs to know about a kind
of unit before any exists (the recruit list, research, the AI's shopping) asks the prototype:
`unitKind(U_Artillery).maxRange()`. `UnitCatalog::instance().create(type, id, owner, pos)` makes a
new unit of the right class.

**`UnitRoster`** (`Game::units`) owns the units on the map as `std::unique_ptr<Unit>`. It iterates
as `Unit&`, keeps the order units joined the game when one is removed (that order breaks ties, so
changing it would change games), and copying it copies every unit with `clone()`. `Game` relies
on that copy to try an attack out on a separate board (`Game::previewVolley`).

## Cities and buildings

`City` is an `Actor`. It records which buildings it has; `City::tax()`, `research()`,
`defensePct()`, `healPerTurn()` and `canRecruitVehicles()` ask each of its buildings what it adds.

```
Building                       name, description, cost; effects default to "none"
 ├─ Factory                    allowsVehicles()
 ├─ Bank                       extraTax(): half the city's tax, rounded up; onBuilt(): first payment now
 ├─ University                 researchPerTurn(): 3 + 2 x size; onBuilt(): discovers a unit
 ├─ Bunker                     defenseBonusPct(): +40
 └─ Hospital                   healPerTurn(): 5; onBuilt(): treats the units inside
```

A building has no state of its own, so `BuildingCatalog` holds one object per kind and cities
point at them. `onBuilt(Game&, City&)` runs once, right after `Game::build()` adds the building.

## The game and a turn

`Game` (`src/game/Game.hpp`) holds the board: settings, map, players, units, cities, the message
log, the event list, the turn number and the random number generator. Every action is a method
that checks the move is allowed, changes the board, appends `GameEvent`s and adds messages for the
players involved. `Game::preview()` works out an attack without making it, using
`combat::strike()` (`src/game/Combat.hpp`) for both blows.

A human turn: the screen (`GameScreen`) turns clicks into `Game` calls, then plays the events
the call produced as animations. A computer turn: the screen calls `ComputerPlayer::step()` once
per animation. Each step is one unit's move or attack, or the city purchases at the end, and the
events play before the next step. `Game::endTurn()` moves to the next living player and starts
their turn: units get ready, units in their own cities heal, tax and research come in.

`GameScreen` is split by concern: `GameScreen.cpp` (setup and frame loop), `GameScreenTurns.cpp`
(computer turns and animations), `GameScreenOrders.cpp` (selection, orders, keys),
`GameScreenMap.cpp` (drawing the map), `GameScreenPanels.cpp` (top bar, side panel, status bar)
and `GameScreenDialogs.cpp` (the windows).

## Rules the code keeps

- **Same seed, same game.** All randomness comes from `Game::rng` (and the map generator's seed),
  never from the clock. The AI and the rules depend on the order of `Game::units` and
  `Game::cities`. `tests/GameTests.cpp` (`SameSeedSameGame`) and the `selftest` check this.
- **Saves stay loadable.** `UnitType` and `BuildingType` numbers are written into save files, so
  new kinds go at the end of their enum, before `U_Count`/`B_Count`. The format is text, version
  3 (`src/save/Save.cpp`), and still loads version 2.
- **No warnings.** Everything builds with `-Wall -Wextra` and no warnings.

## Adding a unit

Say, a Mortar Team: soldiers on foot with a short-range gun.

1. Add `U_MortarTeam` to `src/actors/units/UnitType.hpp`, just before `U_Count`.
2. Write the class in `src/actors/units/types/MortarTeam.hpp` and `.cpp`. Copy the closest existing
   kind (`Artillery.hpp/.cpp` here) and change the name, the numbers in `stats()` and the drawing
   in `paint()`. Pick the base class by behaviour: `FootSoldier`, `Vehicle` or `Gun`. If no base
   fits (a soldier who fires from a distance), derive from the nearest one and override the
   methods that differ, such as `canHit()`, `canStrikeBack()` and `canFireAfterMoving()`.
3. Register it in the `UnitCatalog` constructor (`src/actors/units/UnitCatalog.cpp`):
   `add<MortarTeam>();`, in the same position as in the enum. The catalog throws at startup if
   the order is wrong.
4. Add the `.cpp` to `ironmarch_core` in `CMakeLists.txt`.
5. Run `ironmarch --atlas build/sprites.png` (or the **Sprites** button in Kev-C++) to see the
   sprite in every player colour. Paint team-coloured parts with `palette::kTeam`,
   `kTeamDark` and `kTeamLight`; the atlas recolours those. The atlas has room for 32 kinds.
6. Teach the AI to buy it: `recruitUnits()` in `src/ai/ComputerPlayer.cpp` picks units by role
   (scouts, guns, tanks, anti-tank). Without this the computer players research it but never
   recruit it. The default research order is `kOrder` in `Game::pickResearch()`.
7. Run the tests. `UnitCatalog.HasOneClassPerTypeInOrder`, `Units.StatsAreSane` and
   `Units.EverySpriteHasTeamColouredParts` cover the new class with no changes.

## Adding a building

1. Add it to `src/actors/city/BuildingType.hpp`, just before `B_Count`.
2. Write the class in `src/actors/city/buildings/`, overriding the effects it has (see
   `Building.hpp` for the list). Something that happens once goes in `onBuilt()`.
3. Register it in the `BuildingCatalog` constructor and add any `.cpp` to `CMakeLists.txt`.
4. Give it an icon: add one to `Icon` (`src/ui/Art.hpp`), draw it in `iconArt()`
   (`src/ui/Art.cpp`) and map it in `Art::buildingIcon()`.
5. The save format stores one character per building type, and loading rejects any other length.
   Raise `kVersion` in `src/save/Save.cpp` and accept the old length for the old version.
6. Check that the City window still fits: it lists every building (`dlgCity()` in
   `src/ui/GameScreenDialogs.cpp`).

## Known weak spots

- `Game` exposes its state as public members, and the screen and the AI read and write them
  directly. Moving that behind methods would let `Game` guard its own invariants.
- `Player` is a plain struct with public fields.
- `GameScreen` is one class across six files (about 2,300 lines); the city and research windows
  could become classes of their own.
- `GameEvent` reuses its `other`, `a` and `b` fields for different things per event kind (see the
  comments in `Game.hpp`).
