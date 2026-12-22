cmake_minimum_required(VERSION 3.20)
project(ironmarch VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(SFML 3 REQUIRED COMPONENTS Graphics Audio Window System)

# The game itself: the window, screens, art and sound (SFML), and the developer test modes.
# Kev-C++ runs and debugs this target (ironmarch.kevc).
add_executable(ironmarch
  src/app/main.cpp
  src/app/App.cpp
  src/app/Args.cpp
  src/devtools/AimTest.cpp
  src/devtools/BuyTest.cpp
  src/devtools/ClickTest.cpp
  src/devtools/Screenshot.cpp
  src/devtools/UiSoakTest.cpp
  src/ui/Art.cpp
  src/ui/GameScreen.cpp
  src/ui/GameScreenDialogs.cpp
  src/ui/GameScreenMap.cpp
  src/ui/GameScreenOrders.cpp
  src/ui/GameScreenPanels.cpp
  src/ui/GameScreenTurns.cpp
  src/ui/MapRender.cpp
  src/ui/MenuScreen.cpp
  src/ui/Sound.cpp
  src/ui/Ui.cpp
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
  src/actors/Actor.cpp
  src/actors/units/Unit.cpp
  src/actors/units/UnitCatalog.cpp
  src/actors/units/UnitRoster.cpp
  src/actors/units/types/Artillery.cpp
  src/actors/units/types/BattleTank.cpp
  src/actors/units/types/Bazooka.cpp
  src/actors/units/types/HeavyTank.cpp
  src/actors/units/types/Infantry.cpp
  src/actors/units/types/LightTank.cpp
  src/actors/units/types/Recon.cpp
  src/actors/units/types/RocketLauncher.cpp
  src/actors/city/Building.cpp
  src/actors/city/BuildingCatalog.cpp
  src/actors/city/City.cpp
  src/actors/city/buildings/Bank.cpp
  src/actors/city/buildings/Hospital.cpp
  src/actors/city/buildings/University.cpp
  src/game/Combat.cpp
  src/game/Game.cpp
  src/game/Player.cpp
  src/ai/ComputerPlayer.cpp
  src/save/Save.cpp
  src/devtools/SelfTest.cpp
)
target_include_directories(ironmarch_core PUBLIC src)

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
# scripted clicks through the City window and attack mode.
add_test(NAME selftest COMMAND ironmarch --selftest --turns 120 --seed 3)
add_test(NAME buytest COMMAND ironmarch --buytest --seed 7)
add_test(NAME aimtest COMMAND ironmarch --aimtest --seed 3)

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
