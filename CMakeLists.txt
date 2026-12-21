cmake_minimum_required(VERSION 3.20)
project(ironmarch VERSION 0.1 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SFML 3 REQUIRED COMPONENTS Graphics Audio Window System)

add_executable(ironmarch
  src/main.cpp
  src/Rules.cpp
  src/Map.cpp
  src/Game.cpp
  src/Ai.cpp
  src/Save.cpp
  src/SelfTest.cpp
  src/Art.cpp
  src/Sound.cpp
  src/Ui.cpp
  src/MapRender.cpp
  src/GameScreen.cpp
  src/MenuScreen.cpp
  src/HallOfFame.cpp
  src/Paths.cpp
)
set_target_properties(ironmarch PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
)
target_compile_options(ironmarch PRIVATE -Wall -Wextra)
target_compile_definitions(ironmarch PRIVATE IRONMARCH_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_link_libraries(ironmarch PRIVATE SFML::Graphics SFML::Audio SFML::Window SFML::System)

# Keep the fonts next to the binary so the build folder runs on its own.
add_custom_command(TARGET ironmarch POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:ironmarch>/assets)

enable_testing()
add_test(NAME selftest COMMAND ironmarch --selftest --turns 120 --seed 3)
add_test(NAME buytest COMMAND ironmarch --buytest --seed 7)
add_test(NAME aimtest COMMAND ironmarch --aimtest --seed 3)
