# Ironmarch architecture

This is the map of the code: what lives where, how the classes fit together, and the steps for
the changes people make most often (a new unit, a new building, a new window).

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
| `src/world` | core | `Terrain` (defence and movement costs), `Map`, the map generator (`MapGen`), `Regions` |
| `src/actors` | core | `Actor`, the base class of everything that stands on the map |
| `src/actors/units` | core | `IUnit`, `Unit` and its subclasses, `UnitCatalog`, `UnitRoster` |
| `src/actors/units/types` | core | One class per kind of unit: `Infantry`, `Artillery`, ... |
| `src/actors/city` | core | `City`, `Building`, `BuildingCatalog` |
| `src/actors/city/buildings` | core | One class per building: `Factory`, `Bank`, ... |
| `src/art` | core | `Canvas` (a pixel grid with shapes) and the pieces unit sprites are drawn from |
| `src/game` | core | `Game` (the board and the rules), `Player`, `Pathfinder`, the combat formula |
| `src/ai` | core | `ComputerPlayer`, the AI; `CityGraph`, which it plans long journeys with |
| `src/save` | both | The save format and map files (core); the data folder and Hall of Fame (program) |
| `src/devtools` | both | `SelfTest` (core); the screen-driving test tools (program) |
| `src/ui` | program | Widgets, the sprite atlas, sound, the menu, `GameScreen` and `UnitOrders` |
| `src/ui/map` | program | The camera, drawing on the map, and `MapView`, which draws it all |
| `src/ui/modes` | program | One class per thing the map can be used for: `MoveMode`, `AimMode`, ... |
| `src/ui/animations` | program | One class per animation, and the `AnimationPlayer` |
| `src/ui/dialogs` | program | One class per window over the game: `CityDialog`, `ResearchDialog`, ... |
| `src/ui/panels` | program | The top bar, the side panel and its parts, the status bar |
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
     ├─ AirUnit                flies; needs a Factory; hit only by the AA Tank
     │   ├─ Drone, Helicopter, LightJet, StrikeJet, Warthog
     │   ├─ StealthBomber      isStealth(): enemies see it only near their Radars
     │   └─ Galaxy             capacity() 5, unarmed
     └─ Vehicle                a vehicle; needs a Factory
         ├─ Recon
         ├─ LightTank
         ├─ BattleTank
         ├─ HeavyTank
         ├─ Truck              haulsFromMines(), unarmed
         ├─ Bulldozer          opensMines(), unarmed
         ├─ AATank             range 3, aircraft only; may move and fire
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

**`role()`** says what a unit is for (`UnitRole`: a tank, a gun, a scout, ...). The computer players shop by role.

**`UnitCatalog`** holds one prototype object per `UnitType`. Code that needs to know about a kind
of unit before any exists (the recruit list, research, the AI's shopping) asks the prototype:
`unitKind(U_Artillery).maxRange()`. `UnitCatalog::instance().create(type, id, owner, pos)` makes a
new unit of the right class.

**`UnitRoster`** (`Game::units`) owns the units on the map as `std::unique_ptr<Unit>`. It iterates
as `Unit&`, keeps the order units joined the game when one is removed (that order breaks ties, so
changing it would change games), and copying it copies every unit with `clone()`. `Game` relies
on that copy to try an attack out on a separate board (`Game::previewVolley`).

**Air and ground.** `IUnit::canTarget()` says which kinds a unit's weapons work on, and
`Game::isEnemyTarget()` adds "and its owner can see it". Aircraft do not hold ground: they never block
ground units, so a tile can have a ground unit and an enemy aircraft on it. Use `Game::groundUnitAt()`
to ask who holds a tile.

**Stealth.** `Game::canSee(player, unit)` is the one test. Code that shows or decides something for a
player must go through it, or through the lookups that take a viewer (`unitAt(p, viewer)`,
`unitsAt(p, viewer)`), or it gives stealth aircraft away. `moveMap()` leaves unseen aircraft out too.

**Transports.** `Game::board()` takes a unit out of the roster and into the transport's `cargo()`, so
units aboard are not on the map and no other code has to skip them.

**Movement points.** `movesLeft()` is what a unit can still move this turn. A move spends only
the way there (`spendMoves()`), so a unit can go on until the points are gone. A road tile costs ground
units 1 and plains 2 (`src/world/Terrain.cpp`). `Game::wantsOrders()` tells which units still wait for the
player; it is false for a Truck at work and for a unit that has moved and has nothing else to do.

**Mines.** `Game::mines` holds them and `Tile::mine` is the index. They have no owner: `workedMine(u)` is the
open mine a Truck stands on, and `income()` counts those. `openMine()` is the Bulldozer's order.
`buildMineFactory()` needs the player's Truck there; `Mine::yield()` includes what the factory adds. `MineDialog` is
the window, and `MapView` draws a Truck at work as a badge on its mine.

## Cities and buildings

`City` is an `Actor`. It records which buildings it has; `City::tax()`, `research()`,
`defensePct()`, `healPerTurn()` and `canRecruitVehicles()` ask each of its buildings what it adds.

```
Building                       name, description, cost; effects default to "none"
 ├─ Factory                    allowsVehicles()
 ├─ Bank                       extraTax(): half the city's tax, rounded up; onBuilt(): first payment now
 ├─ University                 researchPerTurn(): 3 + 2 x size; onBuilt(): discovers a unit
 ├─ Bunker                     defenseBonusPct(): +40
 ├─ Hospital                   healPerTurn(): 5; onBuilt(): treats the units inside
 └─ Radar                      radarRange(): 8
```

A building has no state of its own, so `BuildingCatalog` holds one object per kind and cities
point at them. `onBuilt(Game&, City&)` runs once, right after `Game::build()` adds the building.

## The game and a turn

`Game` (`src/game/Game.hpp`) holds the board: settings, map, players, units, cities, the message
log, the event list, the turn number and the random number generator. Every action is a method
that checks the move is allowed, changes the board, appends `GameEvent`s and adds messages for the
players involved. `Game::preview()` works out an attack without making it, using
`combat::strike()` (`src/game/Combat.hpp`) for both blows.

`Game`'s methods are in one file per subject: `GameSetup`, `GameMovement`, `GameCombat`, `GameTransport`,
`GameEconomy` and `GameTurns`, with the lookups in `Game.cpp`. Two jobs have classes of their own.
`Pathfinder` works out where a unit can go (a `MoveMap`), and `Player` knows what its empire can research.

A human turn: the screen (`GameScreen`) turns clicks into `Game` calls, then plays the events
the call produced as animations. A computer turn: the screen calls `ComputerPlayer::step()` once
per animation. Each step is one unit's move or attack, or the city purchases at the end, and the
events play before the next step. `Game::endTurn()` moves to the next living player and starts
their turn: units get ready, units in their own cities heal, tax and research come in.

## The game screen

`GameScreen` owns the game and the parts of the screen, and keeps what they share: who is looking, the
selected unit, the active map mode and the open window. Each part is a `ScreenPart`, a base class with short
names for the things every part needs (`game()`, `me()`, `selected()`, `canCommand()`, `setStatus()`).

```
ScreenPart
 ├─ MapView                    draws the map and passes on clicks
 ├─ MapMode                    what a click on the map does; one is active
 │   └─ MoveMode, AimMode, UnloadMode, BaseMode
 ├─ UnitOrders                 carries out orders, from the map, the buttons or the keys
 ├─ AnimationPlayer            turns GameEvents into Animations and plays them
 ├─ Animation
 │   └─ MoveAnimation, AttackAnimation, DestroyedAnimation, ClaimAnimation, ...
 ├─ Dialog                     a window; the map waits while one is open
 │   └─ CityDialog, ResearchDialog, MenuDialog, HelpDialog, ...
 └─ TopBar, SidePanel (UnitPanel, TilePanel, MessagePanel), StatusBar
```

`MapCamera` turns tiles into screen positions and back. `MapCanvas` draws shapes and text on the map.

A mode or window can replace itself while its own code runs (a button that opens another window). The old
one is kept until the next frame for this reason, so `dismiss()` and `startMode()` are safe to call anywhere.

**Tile sets.** `Art::build()` draws the atlas by code. If `tileSetPath()` finds a file, `Art::loadSet()` adds its tiles
(`readPcx()` in `src/save/Pcx.cpp` decodes it) and `addSetTile()` in `MapRender.cpp` picks the tile for each edge,
road and city. Keep both ways of drawing working: most players have no tile set. Never commit one.

## Large maps and many empires

Maps go up to 1500x1500 (2.25 million tiles, over 2,000 cities) and any number of empires can play,
so the cost of a move, a step of the AI or a frame must not depend on the size of the map:

- **Never loop over all tiles or all units to find a few.** Ask the roster: `units.near(p, r)`,
  `inBox()`, `eachAt()`, `ownedBy()`. All answers come in roster order, so ties still break the same
  way. Looping over all cities is fine now and then.
- **`MoveMap` covers a box around the unit**, not the map: use `canStop()`, `costTo()` and `stops()`.
- **`Map` shares its tiles between copies** until one is changed. Read with `at()`; `edit()` is for
  setting up a map.
- **The AI searches near a unit** (`TileSearch`, up to `kSearchTurns` turns away). With nothing to do
  there it goes from city to city with `CityGraph`, made once per game from `Regions`.
- **The screen draws the tiles in view.** Below 12 pixels a tile it changes to the overview: a texture
  with one pixel per tile, and dots for cities and units (`MapCamera::showsDetail()`).
- **Rivals out of the player's sight are not animated** (`kSight` in `AnimationPlayer`).

Player colours are numbers without a limit. Each has its own empire and leader name
(`src/game/Player.cpp`); there are `kPlayerColorCount` colours to draw with, and higher numbers share
them.

## Starting a game

`generateMap()` makes a `MapData`: terrain, rivers, roads with bridges, neutral cities and mines, no players. `mapToJson()` and
`mapFromJson()` turn it into a file and back ([MAP_FORMAT.md](MAP_FORMAT.md)). `Game::newGame(settings,
data)` starts a game on it. With `settings.chooseBases`, the game is then `placing`: each person in turn
calls `foundBase()`, and after the last one the computer players are placed and turn 1 starts. Without
it every base is placed at once, which is what the tests use.

## Rules the code keeps

- **Same seed, same game.** All randomness comes from `Game::rng` (and the map generator's seed),
  never from the clock. The AI and the rules depend on the order of `Game::units` and
  `Game::cities`. `tests/GameTests.cpp` (`SameSeedSameGame`) and the `selftest` check this.
- **Saves stay loadable.** `UnitType` and `BuildingType` numbers are written into save files, so
  new kinds go at the end of their enum, before `U_Count`/`B_Count`. The format is text, version
  6 (`src/save/Save.cpp`), and still loads versions 2 to 5. A new kind changes the length of the
  research and building lists in the file; loading takes the shorter lists of older saves.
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
4. Say what it is for in `role()`, if its base class does not already say the right thing. The computer
   players then buy it: they pick the best unit they can pay for in each role.
5. Run `ironmarch --atlas build/sprites.png` (or the **Sprites** button in Kev-C++) to see the
   sprite in every player colour. Paint team-coloured parts with `palette::kTeam`,
   `kTeamDark` and `kTeamLight`; the atlas recolours those. The atlas has room for 32 kinds.
6. Give it a place in the Research window with `researchColumn` and `researchRow` in `stats()`. Without one it
   gets the first free place. Units the player has not chosen are researched in the order of `kOrder` in
   `Player::pickResearch()`, then the rest.
7. Run the tests. `UnitCatalog.HasOneClassPerTypeInOrder`, `Units.StatsAreSane` and
   `Units.EverySpriteHasTeamColouredParts` and the `EveryUnit` tests cover the new class with no changes.

CMake finds the new file by itself, and old saves still load.

## Adding a building

1. Add it to `src/actors/city/BuildingType.hpp`, just before `B_Count`.
2. Write the class in `src/actors/city/buildings/`, overriding the effects it has (see
   `Building.hpp` for the list). Something that happens once goes in `onBuilt()`.
3. Register it in the `BuildingCatalog` constructor.
4. Give it an icon in `icon()`: add one to `Icon` (`src/art/Icon.hpp`) and draw it in `iconArt()` (`src/ui/Art.cpp`).
5. Check that the City window still fits: it lists every building (`CityDialog::drawBuildings()`).

## Adding to the screen

New files in `src/ui/dialogs`, `modes`, `animations`, `panels` and `map` are built without a change to `CMakeLists.txt`.

**A window.** Derive from `Dialog`, give it a `name()` and draw it in `draw()`, buttons included. Open it with
`screen_.open<MyDialog>()`, or `openOver<MyDialog>()` to come back to the window before. `ConfirmEndDialog` is a
short one to copy.

**A new order that needs a click on the map.** Derive from `MapMode` and say what `click()` does and what
`hint()` says. Override `findMoves()` or `findTargets()` if the blue and red tiles are not the usual ones. Start it
with `screen_.startMode<MyMode>()`. The order itself goes in `UnitOrders`, so that a key and a button can share it.
`UnloadMode` is a short one to copy.

**An animation.** Add a kind to `Ev` (`src/game/GameEvent.hpp`) and append the event where the rules change the
board. Derive from `Animation` and create it in `AnimationPlayer::animationFor()`. `ClaimAnimation` is a short
one to copy.

**A key.** Add a case to `GameScreen::handleKeys()`, and mention it in `HelpDialog`.

## Known weak spots

- `Game` exposes its state as public members, and the screen and the AI read and write them
  directly. Moving that behind methods would let `Game` guard its own invariants.
- `Player` has public fields.
- The computer players (`src/ai/ComputerPlayer.cpp`) are one long file. The purchases and the unit orders could be
  classes of their own.
- `MenuScreen`, `Art` and the test tools in `src/devtools` still have some very long functions.
- Tests reach into `CityDialog` and `ResearchDialog` through `Dialog::rowOf()`, which only those two use.
- `GameEvent` reuses its `other`, `a` and `b` fields for different things per event kind (see the
  comments in `GameEvent.hpp`).
