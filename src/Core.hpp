#pragma once
// Small shared types: grid positions, a deterministic RNG and a hash.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace im {

struct P {
    int x = 0;
    int y = 0;
    constexpr bool operator==(const P&) const = default;
    constexpr bool operator!=(const P& o) const { return !(*this == o); }
    constexpr P operator+(P o) const { return {x + o.x, y + o.y}; }
    constexpr P operator-(P o) const { return {x - o.x, y - o.y}; }
};

inline constexpr P kNoPos{-1, -1};

inline int chebyshev(P a, P b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }
inline int distSq(P a, P b) {
    const int dx = a.x - b.x;
    const int dy = a.y - b.y;
    return dx * dx + dy * dy;
}

inline constexpr P kDirs8[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
inline constexpr P kDirs4[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

inline uint32_t hash2(int x, int y, uint32_t seed = 0) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// splitmix64: tiny, fast, and its whole state is one integer (easy to save).
class Rng {
public:
    explicit Rng(uint64_t seed = 1) : state(seed) {}
    void reseed(uint64_t seed) { state = seed; }
    uint64_t next() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    // Inclusive range.
    int range(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(next() % static_cast<uint64_t>(hi - lo + 1));
    }
    double unit() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
    bool chance(double p) { return unit() < p; }

    uint64_t state = 1;
};

}  // namespace im
