cmake_minimum_required(VERSION 3.20)
project(ironmarch VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(nlohmann_json 3 REQUIRED)  # map files
find_package(SFML 3 REQUIRED COMPONENTS Graphics Audio Window System)

# Folders with one class per kind of thing. A new file in them is picked up by itself.
file(GLOB UNIT_KINDS CONFIGURE_DEPENDS src/actors/units/types/*.cpp)
file(GLOB BUILDING_KINDS CONFIGURE_DEPENDS src/actors/city/buildings/*.cpp)
file(GLOB SCREEN_PARTS CONFIGURE_DEPENDS src/ui/animations/*.cpp src/ui/dialogs/*.cpp src/ui/map/*.cpp src/ui/modes/*.cpp src/ui/panels/*.cpp)

# The game itself: the window, screens, art and sound (SFML), and the developer test modes.
# Kev-C++ runs and debugs this target (ironmarch.kevc).
add_executable(ironmarch
  src/app/main.cpp
  src/app/App.cpp
  src/app/Args.cpp
  src/app/DesktopEntry.cpp
  src/devtools/AimTest.cpp
  src/devtools/AirTest.cpp
  src/devtools/BaseTest.cpp
  src/devtools/BuyTest.cpp
  src/devtools/ClickTest.cpp
  src/devtools/Screenshot.cpp
  src/devtools/UiSoakTest.cpp
  src/ui/Art.cpp
  src/ui/GameScreen.cpp
  src/ui/MapRender.cpp
  src/ui/MenuScreen.cpp
  src/ui/ScreenPart.cpp
  src/ui/Sound.cpp
  src/ui/Ui.cpp
  src/ui/UnitOrders.cpp
  src/ui/UnitText.cpp
  ${SCREEN_PARTS}
  src/save/HallOfFame.cpp
  src/save/Paths.cpp
)

# The rules of the game: map, units, cities, combat, AI and saving. No graphics, so it can be
# unit tested without a display.
add_library(ironmarch_core STATIC
  src/art/Canvas.cpp
  src/art/UnitSprites.cpp
  src/world/Terrain.cpp
  src/world/Map.cpp
  src/world/MapGen.cpp
  src/world/Mine.cpp
  src/actors/Actor.cpp
  src/actors/units/Unit.cpp
  src/actors/units/UnitCatalog.cpp
  src/actors/units/UnitRoster.cpp
  ${UNIT_KINDS}
  src/actors/city/Building.cpp
  src/actors/city/BuildingCatalog.cpp
  src/actors/city/City.cpp
  ${BUILDING_KINDS}
  src/game/Combat.cpp
  src/game/Game.cpp
  src/game/GameCombat.cpp
  src/game/GameEconomy.cpp
  src/game/GameMovement.cpp
  src/game/GameSetup.cpp
  src/game/GameTransport.cpp
  src/game/GameTurns.cpp
  src/game/MoveMap.cpp
  src/game/Pathfinder.cpp
  src/game/Player.cpp
  src/ai/CityGraph.cpp
  src/ai/ComputerPlayer.cpp
  src/save/MapFile.cpp
  src/save/Pcx.cpp
  src/save/Save.cpp
  src/devtools/SelfTest.cpp
)
target_include_directories(ironmarch_core PUBLIC src)
target_link_libraries(ironmarch_core PRIVATE nlohmann_json::nlohmann_json)

foreach(target ironmarch ironmarch_core)
  target_compile_options(${target} PRIVATE -Wall -Wextra)
endforeach()

target_compile_definitions(ironmarch PRIVATE IRONMARCH_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_link_libraries(ironmarch PRIVATE ironmarch_core SFML::Graphics SFML::Audio SFML::Window SFML::System)

# Keep the fonts next to the binary so the build folder runs on its own.
add_custom_command(TARGET ironmarch POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:ironmarch>/assets)

# ---- tests: "ctest --test-dir build/debug" runs them all
enable_testing()

# Whole-game checks through the real program: a 120-turn AI game with a save/load check, and
# scripted clicks through the City window, attack mode, a transport flight and the zoomed map.
add_test(NAME selftest COMMAND ironmarch --selftest --turns 120 --seed 3)
add_test(NAME buytest COMMAND ironmarch --buytest --seed 7)
add_test(NAME basetest COMMAND ironmarch --basetest --seed 5)
add_test(NAME bigselftest COMMAND ironmarch --selftest --turns 12 --seed 4 --players 40 --map 400x300)
add_test(NAME aimtest COMMAND ironmarch --aimtest --seed 3)
add_test(NAME airtest COMMAND ironmarch --airtest --seed 7)

# Unit tests of the rules (GoogleTest).
option(IRONMARCH_BUILD_TESTS "Build the unit tests (needs GoogleTest)" ON)
if(IRONMARCH_BUILD_TESTS)
  find_package(GTest)
  if(GTest_FOUND)
    include(GoogleTest)
    add_subdirectory(tests)
  else()
    message(STATUS "GoogleTest not found, so the unit tests are skipped (Debian/Ubuntu: sudo apt install libgtest-dev)")
  endif()
endif()
