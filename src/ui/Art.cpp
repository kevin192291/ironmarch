#include "ui/Art.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "actors/city/BuildingCatalog.hpp"
#include "actors/units/UnitCatalog.hpp"
#include "art/Canvas.hpp"
#include "art/Palette.hpp"
#include "core/Geometry.hpp"
#include "core/Random.hpp"
#include "save/Pcx.hpp"
#include "save/Paths.hpp"

namespace im {

namespace {

std::array<sf::Color, kPlayerColorCount> makePlayerColors() {
    std::array<sf::Color, kPlayerColorCount> out{{{56, 104, 224}, {214, 52, 44},  {232, 196, 40},  {150, 72, 204},
                                                  {236, 128, 32}, {40, 188, 196}, {228, 228, 228}, {232, 104, 172}}};
    // The rest go round the colour wheel in steps that keep neighbours apart, light, deep and pale in turn.
    const float sat[] = {0.75f, 0.9f, 0.45f}, val[] = {0.92f, 0.62f, 0.85f};
    for (int i = kPickColors; i < kPlayerColorCount; ++i) {
        const float h = std::fmod(static_cast<float>(i) * 0.618034f, 1.f) * 6.f;
        const float v = val[i % 3], c = v * sat[i % 3], x = c * (1.f - std::abs(std::fmod(h, 2.f) - 1.f));
        const float rgb[6][3] = {{c, x, 0}, {x, c, 0}, {0, c, x}, {0, x, c}, {x, 0, c}, {c, 0, x}};
        const float* p = rgb[std::min(5, static_cast<int>(h))];
        const auto byte = [&](float f) { return static_cast<uint8_t>((f + v - c) * 255.f); };
        out[static_cast<size_t>(i)] = {byte(p[0]), byte(p[1]), byte(p[2])};
    }
    return out;
}

constexpr int kEdgeRow = 4;                               // in the atlas: fringes between grounds, and surf
constexpr int kEdgeVariants = 3;
constexpr int kEdgeKinds = 6;                             // the five grounds, then surf
constexpr int kUnitRow = kEdgeRow + (kEdgeVariants * kEdgeKinds * 8 + 31) / 32;                               // then one row of units per colour
constexpr int kCityRow = kUnitRow + kPlayerColorCount;    // then the cities, 8 colours to a row, neutral last
constexpr int kOwnRows = kCityRow + kPlayerColorCount / 8 + 1;
constexpr int kSetRow = kOwnRows;         // then the tile set, if there is one: 14 rows of 20 tiles as they are,
constexpr int kSetTiles = 280;
constexpr int kCutRow = kSetRow + 14;     // the edges of rock and snow cut out, then the mines and roads, then coasts,
constexpr int kSetCityRow = kCutRow + 3;  // and the cities with a flag: 6 pictures in each colour, neutral last
constexpr int kSetCities = 6;
constexpr int kAtlasRows = kSetCityRow + (kSetCities * (kPlayerColorCount + 1) + 31) / 32;

}  // namespace

sf::Color PlayerColors::operator[](int color) const {
    static const auto kColors = makePlayerColors();
    return kColors[static_cast<size_t>(std::max(0, color) % kPlayerColorCount)];
}

namespace {

using C = Rgba;
using namespace palette;

static_assert(kSpriteSize == kTile, "sprites are one map tile");

Rgba toRgba(sf::Color c) { return {c.r, c.g, c.b, c.a}; }
sf::Color toSf(Rgba c) { return {c.r, c.g, c.b, c.a}; }

float n01(int x, int y, uint32_t s) { return static_cast<float>(hash2(x, y, s) & 0xFFFFu) / 65535.f; }
int ni(int x, int y, uint32_t s, int mod) { return static_cast<int>(hash2(x, y, s) % static_cast<uint32_t>(mod)); }

// ------------------------------------------------------------------ terrain

Canvas speckled(C base, C dark, C light, float pd, float pl, uint32_t seed) {
    Canvas c;
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            const float n = n01(x, y, seed);
            c.set(x, y, n < pd ? dark : (n < pd + pl ? light : base));
        }
    return c;
}

Canvas plains(int v) {
    Canvas c = speckled({86, 140, 52}, {72, 122, 44}, {104, 158, 64}, 0.10f, 0.09f, 11u + static_cast<uint32_t>(v));
    for (int k = 0; k < 7; ++k) {
        const int tx = 1 + ni(k, v, 21, 30);
        const int ty = 2 + ni(k, v, 22, 29);
        c.set(tx, ty, {58, 106, 36});
        c.set(tx, ty - 1, {58, 106, 36});
        c.set(tx + 1, ty, {66, 116, 42});
        c.set(tx - 1, ty - 1, {112, 166, 72});
    }
    return c;
}

Canvas desert(int v) {
    Canvas c = speckled({214, 188, 120}, {194, 166, 100}, {230, 206, 142}, 0.12f, 0.10f, 31u + static_cast<uint32_t>(v));
    for (int k = 0; k < 3; ++k) {
        const int x0 = 2 + ni(k, v, 41, 20);
        const int y0 = 4 + ni(k, v, 42, 24);
        const int len = 5 + ni(k, v, 43, 5);
        for (int i = 0; i < len; ++i) {
            const int yy = y0 - (i > 1 && i < len - 2 ? 1 : 0);
            c.set(x0 + i, yy, {236, 216, 158});
            c.set(x0 + i, yy + 1, {186, 158, 94});
        }
    }
    return c;
}

Canvas rocky(int v) {
    return speckled({112, 122, 76}, {94, 102, 62}, {134, 140, 94}, 0.16f, 0.12f, 51u + static_cast<uint32_t>(v));
}

Canvas swamp(int v) {
    Canvas c = speckled({84, 106, 66}, {70, 90, 58}, {98, 120, 72}, 0.16f, 0.10f, 151u + static_cast<uint32_t>(v));
    for (int k = 0; k < 4; ++k) {  // pools
        const float x = 4.f + static_cast<float>(ni(k, v, 161, 24)), y = 4.f + static_cast<float>(ni(k, v, 162, 24));
        c.ellipse(x, y, 4.5f, 2.2f, {52, 78, 82});
        c.ellipse(x - 0.5f, y - 0.4f, 3.f, 1.1f, {72, 104, 108});
    }
    return c;
}

Canvas snow(int v) {
    Canvas c = speckled({228, 234, 240}, {212, 220, 230}, {240, 244, 248}, 0.10f, 0.14f, 171u + static_cast<uint32_t>(v));
    for (int k = 0; k < 3; ++k) {  // drifts
        const int x0 = 2 + ni(k, v, 181, 20), y0 = 4 + ni(k, v, 182, 24), len = 5 + ni(k, v, 183, 6);
        for (int i = 0; i < len; ++i) c.set(x0 + i, y0 - (i > 1 && i < len - 2 ? 1 : 0), {196, 208, 224});
    }
    return c;
}

Canvas reeds(int v) {
    Canvas c;
    for (int k = 0; k < 9; ++k) {
        const int x = 2 + ni(k, v, 191, 28), y = 10 + ni(k, v, 192, 20), h = 4 + ni(k, v, 193, 4);
        c.line(x, y, x, y - h, {104, 124, 52});
        c.line(x + 1, y, x + 2, y - h + 2, {78, 98, 44});
        if (k % 3 == 0) c.rect(x, y - h - 1, 1, 3, kBrownDark);
    }
    return c;
}

Canvas waterArt(int v, int frame) {
    Canvas c = speckled({38, 84, 160}, {34, 76, 148}, {44, 94, 172}, 0.14f, 0.10f, 61u + static_cast<uint32_t>(v));
    for (int k = 0; k < 6; ++k) {
        const int wx = 1 + ni(k, v, 71, 24) + (frame ? 2 : 0);
        const int wy = 2 + ni(k, v, 72, 28) + ((frame && (k & 1)) ? 1 : 0);
        const int len = 3 + ni(k, v, 73 + static_cast<uint32_t>(frame), 3);
        for (int i = 0; i < len; ++i) c.set(wx + i, wy, {84, 134, 204});
        c.set(wx + len / 2, wy, {150, 190, 232});
        c.set(wx + len / 2, wy + 1, {32, 72, 140});
    }
    return c;
}

Canvas forest(int v) {
    Canvas c;
    struct Tree {
        float x, y;
        bool round;
    };
    std::vector<Tree> trees;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) {
            const int k = row * 3 + col;
            if (ni(k, v, 81, 9) == 0) continue;
            const float x = 5.f + static_cast<float>(col) * 11.f + static_cast<float>(ni(k, v, 82, 5) - 2);
            const float y = 8.f + static_cast<float>(row) * 9.5f + static_cast<float>(ni(k, v, 83, 3) - 1);
            trees.push_back({x, y, ni(k, v, 84, 3) == 0});
        }
    std::sort(trees.begin(), trees.end(), [](const Tree& a, const Tree& b) { return a.y < b.y; });
    for (const Tree& t : trees) {
        const int tx = static_cast<int>(t.x);
        const int ty = static_cast<int>(t.y);
        c.rect(tx, ty + 4, 2, 3, kBrownDark);
        if (t.round) {
            c.circle(t.x + 1.f, t.y + 0.5f, 4.6f, {44, 110, 44});
            c.circle(t.x - 0.2f, t.y - 0.8f, 2.4f, {70, 140, 60});
        } else {
            c.tri(t.x - 4.f, t.y + 5.f, t.x + 6.f, t.y + 5.f, t.x + 1.f, t.y - 7.f, {32, 90, 40});
            c.tri(t.x - 4.f, t.y + 5.f, t.x + 1.f, t.y + 5.f, t.x + 1.f, t.y - 7.f, {54, 120, 52});
        }
    }
    c.outline({18, 46, 22});
    return c;
}

Canvas hills(int v) {
    Canvas c;
    struct Mound {
        float cx, by, rx, ry;
    };
    std::vector<Mound> ms;
    if (v == 0) ms = {{10, 22, 9, 8}, {23, 25, 9, 7}};
    else if (v == 1) ms = {{16, 24, 13, 11}};
    else ms = {{20, 20, 10, 9}, {9, 25, 8, 6}, {27, 28, 5, 4}};
    for (const Mound& m : ms) {
        for (int y = static_cast<int>(m.by - m.ry); y < static_cast<int>(m.by); ++y)
            for (int x = static_cast<int>(m.cx - m.rx); x <= static_cast<int>(m.cx + m.rx); ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - m.cx) / m.rx;
                const float dy = (static_cast<float>(y) + 0.5f - m.by) / m.ry;
                if (dx * dx + dy * dy > 1.f) continue;
                C col{124, 146, 70};
                if (dx < -0.15f && dy < -0.35f) col = {152, 172, 90};
                else if (dx > 0.35f) col = {98, 120, 56};
                if (n01(x, y, 91u + static_cast<uint32_t>(v)) < 0.08f) col = {88, 110, 50};
                c.set(x, y, col);
            }
    }
    c.outline({58, 72, 34});
    return c;
}

Canvas mountains(int v) {
    Canvas c;
    auto peak = [&](float px, float py, float by, float hw) {
        c.tri(px - hw, by, px, py, px, by, {150, 148, 146});
        c.tri(px, py, px + hw, by, px, by, {106, 104, 112});
        const float sy = py + (by - py) * 0.32f;
        c.tri(px - hw * 0.32f, sy, px, py, px, sy + 1.f, {236, 240, 244});
        c.tri(px, py, px + hw * 0.32f, sy, px, sy + 1.f, {200, 206, 214});
    };
    if (v == 0) {
        peak(23, 10, 29, 9);
        peak(12, 4, 30, 11);
    } else if (v == 1) {
        peak(16, 3, 30, 14);
    } else {
        peak(9, 9, 29, 8);
        peak(23, 6, 30, 9);
    }
    c.outline({52, 50, 58});
    return c;
}

// How deep a fringe is at pixel `a` along an edge. The same at both ends, so that tiles side by side join.
float fringeDepth(int a, int variant) {
    static constexpr float kWave[kEdgeVariants][3] = {{1.6f, 0.7f, 0.5f}, {-1.3f, 1.0f, -0.6f}, {0.4f, -1.4f, 0.8f}};
    const float t = static_cast<float>(a) / (kTile - 1) * 6.2831853f;
    const float* w = kWave[variant];
    return 5.f + w[0] * std::sin(t) + w[1] * std::sin(2.f * t) + w[2] * std::sin(3.f * t);
}

// Calls visit(x, y, distance past the fringe's rim) for the pixels of a tile near one side or corner: inside it is below 0.
template <class Visit>
void alongEdge(int side, int variant, Visit visit) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            const int e = kTile - 1;
            float d;
            if (side < 4) {
                const int in = side == 0 ? y : side == 1 ? e - x : side == 2 ? e - y : x;
                d = static_cast<float>(in) - fringeDepth(side % 2 ? y : x, variant);
            } else {
                const float dx = static_cast<float>(side == 4 || side == 5 ? e - x : x) + 0.5f;
                const float dy = static_cast<float>(side == 4 || side == 7 ? y : e - y) + 0.5f;
                d = std::sqrt(dx * dx + dy * dy) - 5.5f;
            }
            visit(x, y, d + n01(x, y, 77u + static_cast<uint32_t>(variant)) * 1.4f - 0.7f);
        }
}

Canvas fringeArt(const Canvas& ground, int side, int variant) {
    Canvas c;
    alongEdge(side, variant, [&](int x, int y, float d) {
        if (d >= 0.f) return;
        C col = ground.get(x, y);
        if (d > -1.2f) col = C(static_cast<uint8_t>(col.r * 4 / 5), static_cast<uint8_t>(col.g * 4 / 5), static_cast<uint8_t>(col.b * 4 / 5));  // a shaded rim
        c.set(x, y, col);
    });
    return c;
}

Canvas shoreArt(int side, int variant) {
    Canvas c;
    const C rows[5] = {{220, 236, 240, 230}, {150, 196, 226, 180}, {110, 164, 214, 130}, {84, 142, 206, 80}, {64, 120, 194, 40}};
    alongEdge(side, variant, [&](int x, int y, float d) {
        const int r = static_cast<int>(std::floor(d));
        if (r < 5) c.set(x, y, rows[std::max(0, r)]);
    });
    return c;
}

// ------------------------------------------------------------------ mines

Canvas mineArt(MineKind k, bool open) {
    Canvas c;
    if (k == MineKind::Wood) {
        auto log = [&](float x, float y) {
            c.thick(x, y, x + 9.f, y, 1.8f, {150, 100, 56});
            c.circle(x + 9.5f, y, 1.8f, {214, 172, 112});
        };
        if (open) {
            c.rect(4, 11, 13, 11, {168, 122, 74});  // the saw shed
            for (int x = 6; x < 17; x += 3) c.rect(x, 12, 1, 10, {136, 94, 54});
            c.tri(2, 11, 19, 11, 10.5f, 4, {126, 60, 42});
            c.rect(8, 16, 5, 6, kBlack);
            c.circle(20.f, 19.f, 3.6f, kMetalLight);
            c.circle(20.f, 19.f, 1.2f, kMetalDark);
            log(16.f, 27.f);
            log(4.f, 27.f);
            log(10.f, 24.f);
        } else {
            for (const auto& [x, y] : {std::pair{8.f, 14.f}, std::pair{22.f, 11.f}, std::pair{24.f, 23.f}}) {
                c.rect(static_cast<int>(x) - 2, static_cast<int>(y), 5, 4, kBrownDark);  // stumps
                c.ellipse(x + 0.5f, y, 3.f, 1.6f, {214, 172, 112});
            }
            log(4.f, 24.f);
            log(6.f, 21.f);
        }
        c.outline({44, 30, 18});
        return c;
    }
    const bool gold = k == MineKind::Gold;
    const C rock = gold ? C(150, 136, 112) : C(104, 104, 110), shade = gold ? C(116, 102, 82) : C(76, 76, 84), light = gold ? C(184, 170, 140) : C(136, 136, 144);
    const C ore = gold ? C(255, 214, 60) : C(24, 24, 28);
    c.ellipse(16.f, 21.f, 13.f, 7.f, shade);
    c.ellipse(14.f, 17.f, 10.f, 9.f, rock);
    c.ellipse(11.f, 13.f, 5.f, 4.f, light);
    c.rect(3, 26, 26, 6, kTransparent);
    for (int i = 0; i < (open ? 7 : 11); ++i) {
        const int x = 6 + ni(i, gold, 201, 19), y = 10 + ni(i, gold, 202, 14);
        c.rect(x, y, 2, 2, ore);
        c.set(x, y, gold ? C(255, 244, 170) : C(70, 70, 80));
    }
    if (open) {
        c.rect(10, 15, 10, 11, kBlack);  // the way in, with timbers
        c.rect(9, 14, 2, 12, kBrown);
        c.rect(19, 14, 2, 12, kBrown);
        c.rect(8, 12, 14, 3, kBrown);
        c.rect(8, 12, 14, 1, {170, 120, 74});
        c.rect(12, 27, 18, 1, kMetalDark);  // rails and an ore cart
        c.rect(21, 21, 8, 5, kMetal);
        c.ellipse(25.f, 21.f, 3.6f, 1.8f, ore);
        c.circle(23.f, 26.5f, 1.3f, kDark);
        c.circle(27.f, 26.5f, 1.3f, kDark);
    }
    c.outline({34, 30, 30});
    return c;
}

// ------------------------------------------------------------------ roads

Canvas roadArt(int mask) {
    Canvas c;
    const C edge{118, 100, 70};
    const C base{178, 158, 116};
    const C light{198, 180, 140};
    auto band = [&](int x0, int y0, int x1, int y1) {
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const float n = n01(x, y, 501u);
                c.set(x, y, n < 0.12f ? edge : (n < 0.24f ? light : base));
            }
    };
    const int a = 12, b = 20;  // band from 12 to 19 inclusive
    band(a, a, b, b);
    if (mask & 1) band(a, 0, b, a);
    if (mask & 2) band(b, a, kTile, b);
    if (mask & 4) band(a, b, b, kTile);
    if (mask & 8) band(0, a, a, b);
    // Darker kerbs along the sides of each arm.
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            if (c.get(x, y).a == 0) continue;
            const bool open = c.get(x - 1, y).a == 0 || c.get(x + 1, y).a == 0 || c.get(x, y - 1).a == 0 || c.get(x, y + 1).a == 0;
            const bool border = x == 0 || y == 0 || x == kTile - 1 || y == kTile - 1;
            if (open && !border) c.set(x, y, edge);
        }
    return c;
}

Canvas bridgeArt(int mask) {
    Canvas c;
    const C plank{164, 118, 70}, gap{120, 82, 46}, rail{88, 58, 34};
    const bool across = (mask & 10) || !(mask & 5);
    for (int side = 0; side < 4; ++side) {
        if (!(mask >> side & 1)) continue;
        const bool horizontal = side % 2 == 1;
        for (int along = side == 0 || side == 3 ? 0 : 9; along < (side == 0 || side == 3 ? 23 : kTile); ++along)
            for (int t = 9; t < 23; ++t) {
                const C col = t == 9 || t == 22 ? rail : along % 4 == 3 ? gap : plank;
                c.set(horizontal ? along : t, horizontal ? t : along, col);
            }
    }
    if (mask == 0) c.rect(9, 9, 14, 14, plank);
    // The middle, planked the way most of the bridge goes.
    for (int y = 10; y < 22; ++y)
        for (int x = 10; x < 22; ++x) c.set(x, y, (across ? x : y) % 4 == 3 ? gap : plank);
    return c;
}

// ------------------------------------------------------------------ icons

Canvas iconArt(Icon i) {
    Canvas c(16, 16);
    switch (i) {
        case Icon::Money:
            c.circle(8.f, 8.f, 6.5f, {226, 180, 44});
            c.circle(8.f, 8.f, 4.6f, {250, 216, 96});
            c.line(9, 5, 6, 5, {170, 120, 20});
            c.line(6, 5, 5, 8, {170, 120, 20});
            c.line(5, 8, 6, 11, {170, 120, 20});
            c.line(6, 11, 9, 11, {170, 120, 20});
            c.outline({110, 76, 10});
            break;
        case Icon::Research:
            c.tri(2.5f, 15, 13.5f, 15, 8, 4, {120, 214, 250});
            c.rect(6, 1, 4, 5, {214, 236, 244});
            c.tri(3.5f, 15, 12.5f, 15, 8, 9, {60, 170, 230});
            c.set(7, 12, {230, 250, 255});
            c.set(9, 10, {230, 250, 255});
            c.outline({20, 50, 80});
            break;
        case Icon::Defense:
            c.rect(3, 2, 10, 7, {176, 184, 196});
            c.tri(3, 9, 13, 9, 8, 15.5f, {176, 184, 196});
            c.rect(7, 2, 2, 11, {60, 90, 170});
            c.outline({40, 40, 50});
            break;
        case Icon::Factory:
            c.rect(1, 8, 14, 7, {170, 120, 90});
            for (int k = 0; k < 3; ++k) c.tri(1.f + k * 4.6f, 8, 5.6f + k * 4.6f, 8, 5.6f + k * 4.6f, 4, {150, 104, 78});
            c.rect(11, 1, 3, 7, {120, 110, 104});
            c.rect(3, 10, 2, 2, {250, 220, 120});
            c.rect(7, 10, 2, 2, {250, 220, 120});
            c.rect(11, 12, 3, 3, {80, 60, 50});
            c.outline({50, 34, 26});
            break;
        case Icon::Bank:
            c.tri(1, 5, 15, 5, 8, 0.5f, {220, 214, 196});
            c.rect(1, 5, 14, 2, {200, 194, 176});
            for (int x : {2, 6, 10}) c.rect(x, 7, 2, 6, {232, 228, 214});
            c.rect(1, 13, 14, 2, {200, 194, 176});
            c.set(8, 3, {200, 150, 30});
            c.outline({70, 64, 52});
            break;
        case Icon::University:
            c.tri(0.5f, 6, 8, 2, 15.5f, 6, {40, 40, 60});
            c.tri(0.5f, 6, 8, 10, 15.5f, 6, {60, 60, 86});
            c.rect(4, 8, 8, 4, {50, 50, 74});
            c.line(14, 6, 14, 12, {230, 190, 40});
            c.set(14, 13, {230, 190, 40});
            c.outline({16, 16, 24});
            break;
        case Icon::Bunker:
            for (int k = 0; k < 3; ++k) c.ellipse(3.5f + k * 4.5f, 12.f, 2.6f, 1.9f, {196, 176, 124});
            for (int k = 0; k < 2; ++k) c.ellipse(5.8f + k * 4.5f, 8.6f, 2.6f, 1.9f, {210, 190, 138});
            c.ellipse(8.f, 5.4f, 2.6f, 1.9f, {196, 176, 124});
            c.outline({90, 76, 46});
            break;
        case Icon::Hospital:
            c.rect(1, 1, 14, 14, {244, 244, 244});
            c.rect(6, 3, 4, 10, {210, 30, 30});
            c.rect(3, 6, 10, 4, {210, 30, 30});
            c.outline({90, 90, 90});
            break;
        case Icon::Move:
            c.rect(3, 9, 9, 4, {120, 90, 60});
            c.rect(3, 3, 4, 7, {120, 90, 60});
            c.rect(3, 12, 11, 2, {50, 40, 30});
            c.outline({40, 30, 20});
            break;
        case Icon::Attack:
            c.circle(8.f, 8.f, 6.f, {200, 40, 30});
            c.circle(8.f, 8.f, 4.f, kTransparent);
            c.rect(7, 0, 2, 16, {200, 40, 30});
            c.rect(0, 7, 16, 2, {200, 40, 30});
            c.rect(7, 7, 2, 2, kTransparent);
            break;
        case Icon::Range:
            c.circle(8.f, 8.f, 7.f, {200, 40, 30});
            c.circle(8.f, 8.f, 5.f, {250, 250, 250});
            c.circle(8.f, 8.f, 3.f, {200, 40, 30});
            c.circle(8.f, 8.f, 1.f, {250, 250, 250});
            break;
        case Icon::Star:
            c.tri(8, 0.5f, 10.5f, 6, 5.5f, 6, {250, 210, 40});
            c.tri(0.5f, 6, 15.5f, 6, 8, 10.5f, {250, 210, 40});
            c.tri(8, 9, 3, 15.5f, 5.5f, 7, {250, 210, 40});
            c.tri(8, 9, 13, 15.5f, 10.5f, 7, {250, 210, 40});
            c.outline({120, 90, 10});
            break;
        case Icon::Radar:
            c.tri(4, 15, 12, 15, 8, 8, {120, 124, 134});
            c.ellipse(7.f, 6.f, 6.f, 4.5f, {204, 210, 218});
            c.ellipse(8.5f, 5.f, 4.f, 2.8f, {120, 150, 180});
            c.line(8, 5, 12, 1, {60, 60, 70});
            c.rect(12, 0, 2, 2, {220, 50, 30});
            c.outline({40, 44, 54});
            break;
        default:
            break;
    }
    return c;
}

// ------------------------------------------------------------------ effects

Canvas explosionArt(int frame) {
    Canvas c;
    const float r = 5.f + static_cast<float>(frame) * 3.6f;
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - 16.f;
            const float dy = static_cast<float>(y) + 0.5f - 17.f;
            const float wobble = 0.75f + 0.5f * n01(x / 2, y / 2, 300u + static_cast<uint32_t>(frame));
            const float d = std::sqrt(dx * dx + dy * dy) / (r * wobble);
            if (d > 1.f) continue;
            C col;
            if (frame == 3) {
                col = d < 0.5f ? C(96, 90, 84, 200) : C(70, 66, 62, 150);
                if (n01(x, y, 310u) < 0.06f) col = C(255, 150, 40);
            } else if (d < 0.35f) {
                col = C(255, 250, 210);
            } else if (d < 0.6f) {
                col = C(255, 214, 80);
            } else if (d < 0.85f) {
                col = C(242, 120, 30);
            } else {
                col = C(190, 50, 20);
            }
            c.set(x, y, col);
        }
    return c;
}

// ------------------------------------------------------------------ cities

void house(Canvas& c, int x, int y, int w, int h, int roofH) {
    c.rect(x, y, w, h, {214, 204, 182});
    c.rect(x + w - 1, y, 1, h, {168, 158, 138});
    for (int wx = x + 1; wx < x + w - 1; wx += 2) c.set(wx, y + 2, {60, 70, 96});
    c.rect(x + w / 2, y + h - 2, 1, 2, kBrownDark);
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(w);
    c.tri(fx - 1.f, fy, fx + fw + 1.f, fy, fx + fw / 2.f, fy - static_cast<float>(roofH), {176, 74, 52});
    c.tri(fx + fw / 2.f, fy - static_cast<float>(roofH), fx + fw + 1.f, fy, fx + fw / 2.f, fy, {140, 56, 40});
}

void block(Canvas& c, int x, int y, int w, int h) {
    c.rect(x, y, w, h, {176, 176, 184});
    c.rect(x + w - 1, y, 1, h, {130, 130, 140});
    c.rect(x, y, w, 1, {210, 210, 216});
    for (int wy = y + 2; wy < y + h - 1; wy += 3)
        for (int wx = x + 1; wx < x + w - 1; wx += 2) c.set(wx, wy, (wx * 3 + wy) % 4 ? C(250, 222, 120) : C(70, 80, 100));
}

void flag(Canvas& c, int x, int top) {
    c.line(x, top, x, top + 9, kBlack);
    c.rect(x + 1, top, 6, 4, kTeam);
    c.rect(x + 1, top + 3, 6, 1, kTeamDark);
    c.rect(x + 1, top, 6, 1, kTeamLight);
}

Canvas cityArt(int size) {
    Canvas ground;
    ground.ellipse(16.f, 21.f, 14.f, 9.f, C(150, 136, 108, 210));
    Canvas b;
    switch (size) {
        case 1:
            house(b, 6, 16, 8, 7, 5);
            house(b, 17, 19, 8, 6, 4);
            house(b, 10, 24, 6, 4, 3);
            flag(b, 23, 5);
            break;
        case 2:
            house(b, 4, 15, 8, 7, 5);
            block(b, 14, 10, 7, 12);
            house(b, 21, 18, 8, 6, 4);
            house(b, 9, 24, 7, 4, 3);
            flag(b, 25, 4);
            break;
        case 3:
            block(b, 5, 9, 7, 14);
            block(b, 13, 5, 8, 18);
            block(b, 22, 11, 6, 12);
            house(b, 4, 24, 7, 4, 3);
            house(b, 20, 24, 8, 4, 3);
            flag(b, 17, 0);
            break;
        default: {
            // Capital: a domed hall between towers.
            block(b, 3, 8, 6, 16);
            block(b, 23, 8, 6, 16);
            b.rect(9, 14, 14, 10, {222, 216, 200});
            for (int x = 10; x < 22; x += 3) b.rect(x, 16, 1, 7, {176, 170, 156});
            b.rect(9, 13, 14, 1, {190, 184, 168});
            b.ellipse(16.f, 13.f, 6.f, 5.f, kTeam);
            b.ellipse(14.5f, 11.5f, 2.5f, 1.8f, kTeamLight);
            b.rect(10, 13, 13, 1, kTeamDark);
            flag(b, 16, 0);
            b.rect(14, 21, 4, 3, kBrownDark);
            break;
        }
    }
    b.outline(kOutline);
    ground.over(b);
    return ground;
}

Canvas bunkerArt() {
    Canvas c;
    const C bag{200, 182, 130};
    const C bagD{160, 142, 96};
    for (int k = 0; k < 7; ++k) {
        c.ellipse(3.5f + static_cast<float>(k) * 4.2f, 29.f, 2.4f, 1.8f, k % 2 ? bag : bagD);
        if (k < 6) c.ellipse(5.6f + static_cast<float>(k) * 4.2f, 26.6f, 2.4f, 1.8f, k % 2 ? bagD : bag);
    }
    c.outline({80, 66, 40});
    return c;
}

}  // namespace

bool Art::build() {
    image = sf::Image({1024, kAtlasRows * kTile}, sf::Color::Transparent);
    auto put = [&](const Canvas& c, int col, int row) {
        for (int y = 0; y < c.height(); ++y)
            for (int x = 0; x < c.width(); ++x)
                image.setPixel({static_cast<unsigned>(col * kTile + x), static_cast<unsigned>(row * kTile + y)}, toSf(c.get(x, y)));
    };
    for (int f = 0; f < 2; ++f)
        for (int v = 0; v < 3; ++v) put(waterArt(v, f), f * 3 + v, 0);
    for (int v = 0; v < 4; ++v) {
        put(plains(v), 6 + v, 0);
        put(desert(v), 10 + v, 0);
    }
    for (int v = 0; v < 2; ++v) put(rocky(v), 14 + v, 0);
    for (int v = 0; v < 4; ++v) {
        put(swamp(v), 16 + v, 0);
        put(snow(v), 20 + v, 0);
    }
    for (int v = 0; v < 3; ++v) put(reeds(v), 9 + v, 1);
    for (int m = 0; m < 16; ++m) put(bridgeArt(m), 16 + m, 1);
    for (int k = 0; k < static_cast<int>(MineKind::Count); ++k)
        for (int open = 0; open < 2; ++open) put(mineArt(static_cast<MineKind>(k), open), 5 + 2 * k + open, 3);
    const Canvas grounds[] = {swamp(0), desert(0), plains(0), rocky(0), snow(0)};  // by rank
    for (int v = 0; v < kEdgeVariants; ++v)
        for (int side = 0; side < 8; ++side)
            for (int g = 0; g < kEdgeKinds; ++g) {
                const int k = (v * kEdgeKinds + g) * 8 + side;
                put(g < 5 ? fringeArt(grounds[g], side, v) : shoreArt(side, v), k % 32, kEdgeRow + k / 32);
            }
    for (int v = 0; v < 3; ++v) {
        put(forest(v), v, 1);
        put(hills(v), 3 + v, 1);
        put(mountains(v), 6 + v, 1);
    }
    for (int m = 0; m < 16; ++m) put(roadArt(m), m, 2);
    for (int i = 0; i < static_cast<int>(Icon::Count); ++i) {
        const Canvas ic = iconArt(static_cast<Icon>(i));
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                image.setPixel({static_cast<unsigned>((16 + i / 2) * kTile + (i % 2) * 16 + x), static_cast<unsigned>(2 * kTile + y)},
                               toSf(ic.get(x, y)));
    }
    for (int f = 0; f < 4; ++f) put(explosionArt(f), f, 3);
    put(bunkerArt(), 4, 3);
    {
        Canvas wc;
        wc.rect(0, 0, kTile, kTile, kWhite);
        put(wc, 31, 3);
    }
    // Each unit draws itself (Unit::paint); here it is copied once per player colour.
    for (int t = 0; t < U_Count; ++t) {
        const Canvas base = unitKind(t).sprite();
        for (int col = 0; col < kPlayerColorCount; ++col) {
            Canvas c = base;
            c.recolor(toRgba(kPlayerColors[col]));
            put(c, t, kUnitRow + col);
        }
    }
    for (int size = 1; size <= 4; ++size) {
        const Canvas base = cityArt(size);
        for (int col = 0; col <= kPlayerColorCount; ++col) {
            Canvas c = base;
            c.recolor(toRgba(col < kPlayerColorCount ? kPlayerColors[col] : kNeutralColor));
            put(c, (col % 8) * 4 + size - 1, kCityRow + col / 8);
        }
    }
    if (const std::string set = tileSetPath(); !set.empty()) {
        set_ = loadSet(set);
        if (!set_) std::fprintf(stderr, "Not a tile set this game can use: %s\n", set.c_str());
    }
    return atlas.loadFromImage(image);
}

bool Art::loadSet(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    const std::string data{std::istreambuf_iterator<char>(in), {}};
    Pcx pic;
    if (!readPcx(data, pic) || pic.w < 20 * kTile || pic.h < 14 * kTile) return false;
    constexpr uint8_t kClear = 0;  // around units
    // Pure blue stands for the owner's colour.
    std::array<bool, 256> flag{};
    for (size_t i = 0; i < 256; ++i) flag[i] = pic.palette[i][0] < 16 && pic.palette[i][1] < 16 && pic.palette[i][2] > 240;
    const auto number = [&](int tile, int x, int y) { return pic.at(tile % 20 * kTile + x, tile / 20 * kTile + y); };
    const auto color = [&](uint8_t i) { return sf::Color(pic.palette[i][0], pic.palette[i][1], pic.palette[i][2]); };
    const auto grassy = [](sf::Color c) { return c.g > c.b + 25 && c.g > c.r + 8; };
    // Copies a tile to a cell of the atlas; pixel(x, y, palette number) gives each colour.
    const auto copy = [&](int tile, int col, int row, auto pixel) {
        for (int y = 0; y < kTile; ++y)
            for (int x = 0; x < kTile; ++x)
                image.setPixel({static_cast<unsigned>(col * kTile + x), static_cast<unsigned>(row * kTile + y)}, pixel(x, y, number(tile, x, y)));
    };
    for (int t = 0; t < kSetTiles; ++t) copy(t, t % 20, kSetRow + t / 20, [&](int, int, uint8_t i) { return color(i); });

    // Rock is grey and snow white or bluish; the trees and grass around them are green.
    for (int k = 0; k < 28; ++k)
        copy(k < 14 ? 16 + k : 77 + k - 14, k, kCutRow, [&](int, int, uint8_t i) {
            const sf::Color c = color(i);
            const bool green = c.g > c.b + 12;
            return green || (k >= 14 && c.b < 120) ? sf::Color::Transparent : c;
        });

    for (int k = 0; k < 11; ++k)
        copy(30 + k, 6 + k, kCutRow + 1, [&](int, int, uint8_t i) {
            const sf::Color c = color(i);
            const bool grey = std::abs(c.r - c.g) < 12 && std::abs(c.g - c.b) < 12, line = c.r > 180 && c.g > 180 && c.b < 120;
            return grey || line ? c : sf::Color::Transparent;
        });
    for (int k = 0; k < 24; ++k)
        copy(48 + k % 12, k, kCutRow + 2, [&](int x, int y, uint8_t i) {
            const sf::Color c = color(i);
            return grassy(c) ? color(number(k < 12 ? 63 : 77, x, y)) : c;
        });

    // Mines: closed as they are, open ones with a white flag. The land around them is cut away.
    const int mines[][2] = {{132, 208}, {92, 202}, {93, 200}};  // by MineKind
    for (int k = 0; k < 3; ++k)
        for (int open = 0; open < 2; ++open) {
            const int tile = mines[k][open];
            std::array<bool, kTile * kTile> snow{};
            if (k == 0) {  // what joins up with the rim and is as light as snow
                const auto light = [&](int x, int y) {
                    const sf::Color c = color(number(tile, x, y));
                    return c.b > 125 && c.b + 6 >= c.r;
                };
                std::vector<P> todo;
                const auto look = [&](P p) {
                    if (p.x < 0 || p.y < 0 || p.x >= kTile || p.y >= kTile || snow[static_cast<size_t>(p.y * kTile + p.x)] || !light(p.x, p.y)) return;
                    snow[static_cast<size_t>(p.y * kTile + p.x)] = true;
                    todo.push_back(p);
                };
                for (int i = 0; i < kTile; ++i)
                    for (P p : {P{i, 0}, P{i, kTile - 1}, P{0, i}, P{kTile - 1, i}}) look(p);
                while (!todo.empty()) {
                    const P p = todo.back();
                    todo.pop_back();
                    for (P d : kDirs4) look(p + d);
                }
            }
            copy(tile, k * 2 + open, kCutRow + 1, [&](int x, int y, uint8_t i) {
                if (snow[static_cast<size_t>(y * kTile + x)]) return sf::Color::Transparent;
                if (k < 2 && grassy(color(i))) return sf::Color::Transparent;
                return flag[i] ? sf::Color(240, 240, 240) : color(i);
            });
        }

    const int cities[kSetCities] = {201, 206, 205, 204, 209, 203};  // on grass, in woods, on sand, on snow, large, capital
    const int noFlag[kSetCities] = {91, 109, 112, 82, 209, 203};
    for (int c = 0; c <= kPlayerColorCount; ++c)
        for (int k = 0; k < kSetCities; ++k) {
            const int at = c * kSetCities + k;
            const sf::Color owner = c < kPlayerColorCount ? kPlayerColors[c] : kNeutralColor;
            copy((c < kPlayerColorCount ? cities : noFlag)[k], at % 32, kSetCityRow + at / 32, [&](int, int, uint8_t i) {
                if ((k == 0 || k == 4) && grassy(color(i))) return sf::Color::Transparent;  // so that it can stand on a coast
                return flag[i] ? owner : color(i);
            });
        }

    // The units it has a picture of, on a bar in their owner's colour. The others keep the game's own.
    for (int type = 0; type < U_Count; ++type) {
        const int tile = unitKind(type).stats().tileSetPicture;
        if (tile < 0) continue;
        for (int c = 0; c < kPlayerColorCount; ++c)
            copy(tile, type, kUnitRow + c, [&](int x, int y, uint8_t i) {
                if (i != kClear && !flag[i]) return color(i);
                if (y >= 28 && x >= 4 && x < 28) return y == 28 || y == 31 || x == 4 || x == 27 ? sf::Color(20, 20, 20) : kPlayerColors[c];
                return sf::Color::Transparent;
            });
    }
    return true;
}

static sf::IntRect cell(int col, int row) { return sf::IntRect({col * kTile, row * kTile}, {kTile, kTile}); }

sf::IntRect Art::water(int variant, int frame) const { return cell((frame & 1) * 3 + variant % 3, 0); }

sf::IntRect Art::base(Terrain t, int variant) const {
    switch (t) {
        case Terrain::Water: return water(variant, 0);
        case Terrain::Desert: return cell(10 + variant % 4, 0);
        case Terrain::Mountains: return cell(14 + variant % 2, 0);
        case Terrain::Swamp: return cell(16 + variant % 4, 0);
        case Terrain::Snow: return cell(20 + variant % 4, 0);
        default: return cell(6 + variant % 4, 0);
    }
}

sf::IntRect Art::feature(Terrain t, int variant) const {
    switch (t) {
        case Terrain::Forest: return cell(variant % 3, 1);
        case Terrain::Hills: return cell(3 + variant % 3, 1);
        case Terrain::Mountains: return cell(6 + variant % 3, 1);
        case Terrain::Swamp: return cell(9 + variant % 3, 1);
        default: return sf::IntRect({0, 0}, {0, 0});
    }
}

int Art::groundRank(Terrain t) {
    switch (t) {
        case Terrain::Water: return -1;
        case Terrain::Swamp: return 0;
        case Terrain::Desert: return 1;
        case Terrain::Mountains: return 3;
        case Terrain::Snow: return 4;
        default: return 2;  // grass, with or without trees and hills
    }
}
static sf::IntRect edgeCell(int kind, int side, int variant) {
    const int k = (variant % kEdgeVariants * kEdgeKinds + kind) * 8 + side;
    return cell(k % 32, kEdgeRow + k / 32);
}
sf::IntRect Art::fringe(Terrain t, int side, int variant) const { return edgeCell(std::max(0, groundRank(t)), side, variant); }
sf::IntRect Art::shore(int side, int variant) const { return edgeCell(5, side, variant); }
sf::IntRect Art::bridge(int mask) const { return cell(16 + (mask & 15), 1); }
sf::IntRect Art::setTile(int index) const { return cell(index % 20, kSetRow + index / 20); }
sf::IntRect Art::setCoast(int index, bool snow) const { return cell(index - 48 + (snow ? 12 : 0), kCutRow + 2); }
sf::IntRect Art::setCut(int index) const {
    if (index >= 30 && index <= 40) return cell(index - 30 + 6, kCutRow + 1);
    return cell(index < 77 ? index - 16 : index - 77 + 14, kCutRow);
}
sf::IntRect Art::setCity(Terrain ground, int size, int color) const {
    int k = ground == Terrain::Forest ? 1 : ground == Terrain::Desert ? 2 : ground == Terrain::Snow ? 3 : 0;
    if (size >= 4) k = 5;
    else if (size == 3) k = 4;
    const int at = (color < 0 ? kPlayerColorCount : color % kPlayerColorCount) * kSetCities + k;
    return cell(at % 32, kSetCityRow + at / 32);
}
sf::Color Art::mapColor(Terrain t, sf::Color ownColor) const {
    if (!set_) return ownColor;
    switch (t) {
        case Terrain::Water: return {72, 72, 160};
        case Terrain::Plains: return {58, 108, 6};
        case Terrain::Forest: return {52, 74, 28};
        case Terrain::Hills: return {92, 112, 44};
        case Terrain::Mountains: return {118, 118, 118};
        case Terrain::Desert: return {202, 178, 132};
        case Terrain::Snow: return {214, 220, 236};
        default: return ownColor;
    }
}
sf::IntRect Art::mine(MineKind k, bool open) const {
    if (set_) return cell(static_cast<int>(k) * 2 + (open ? 1 : 0), kCutRow + 1);
    return cell(5 + 2 * static_cast<int>(k) + (open ? 1 : 0), 3);
}
sf::IntRect Art::road(int mask) const { return cell(mask & 15, 2); }
sf::IntRect Art::unit(int type, int color) const { return cell(type, kUnitRow + std::max(0, color) % kPlayerColorCount); }
sf::Image Art::appIcon() const {
    const sf::IntRect tank = unit(U_LightTank, 0);
    sf::Image icon(sf::Vector2u(tank.size), sf::Color::Transparent);
    (void)icon.copy(image, {0, 0}, tank);
    return icon;
}
sf::IntRect Art::city(int size, int color) const {
    if (set_) return setCity(Terrain::Plains, size, color);
    const int col = color < 0 ? kPlayerColorCount : color % kPlayerColorCount;
    return cell((col % 8) * 4 + std::clamp(size, 1, 4) - 1, kCityRow + col / 8);
}
sf::IntRect Art::bunker() const { return cell(4, 3); }
sf::IntRect Art::icon(Icon i) const {
    const int k = static_cast<int>(i);
    return sf::IntRect({(16 + k / 2) * kTile + (k % 2) * 16, 2 * kTile}, {16, 16});
}
sf::IntRect Art::buildingIcon(int b) const {
    return icon(buildingKind(b).icon());
}
sf::IntRect Art::explosion(int frame) const { return cell(std::clamp(frame, 0, 3), 3); }
sf::IntRect Art::white() const { return sf::IntRect({31 * kTile + 8, 3 * kTile + 8}, {1, 1}); }

}  // namespace im
