# Unit tests for the game rules (ironmarch_core). No window or display needed.
add_executable(ironmarch_tests
  TestHelpers.cpp
  UnitTests.cpp
  CombatTests.cpp
  CityTests.cpp
  UnitRosterTests.cpp
  GameTests.cpp
  AirTests.cpp
  SaveTests.cpp
  MapTests.cpp
  MineTests.cpp
  ExtendingTests.cpp
)
target_compile_options(ironmarch_tests PRIVATE -Wall -Wextra)
target_link_libraries(ironmarch_tests PRIVATE ironmarch_core GTest::gtest GTest::gtest_main)
gtest_discover_tests(ironmarch_tests)
