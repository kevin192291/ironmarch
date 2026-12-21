#pragma once

#include <cstdint>

namespace im {

// Headless all-computer game used to check the rules and the AI. Returns 0 if
// every invariant held.
int runSelfTest(int turns, uint64_t seed, int players, int mapW, int mapH, bool verbose);

}  // namespace im
