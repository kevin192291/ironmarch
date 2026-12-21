#include "Art.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Core.hpp"

namespace im {

const sf::Color kPlayerColors[kMaxPlayers] = {{56, 104, 224}, {214, 52, 44},  {232, 196, 40},  {150, 72, 204},
                                              {236, 128, 32}, {40, 188, 196}, {228, 228, 228}, {232, 104, 172}};

namespace {

using C = sf::Color;

// Marker colours replaced by each player's colour.
const C kT0{255, 0, 255};
const C kT1{160, 0, 160};
const C kT2{255, 150, 255};

const C kOutline{20, 18, 24};
const C kSkin{236, 196, 160};
const C kMetal{150, 154, 162};
const C kMetalD{96, 100, 110};
const C kMetalL{204, 208, 214};
const C kDark{56, 56, 62};
const C kBlack{26, 26, 30};
const C kBrown{134, 88, 50};
const C kBrownD{92, 58, 30};
const C kGlass{130, 220, 255};
const C kRed{220, 50, 30};

float n01(int x, int y, uint32_t s) { return static_cast<float>(hash2(x, y, s) & 0xFFFFu) / 65535.f; }
int ni(int x, int y, uint32_t s, int mod) { return static_cast<int>(hash2(x, y, s) % static_cast<uint32_t>(mod)); }

struct Canvas {
    int w;
    int h;
    std::vector<C> px;

    explicit Canvas(int width = kTile, int height = kTile)
        : w(width), h(height), px(static_cast<size_t>(width * height), C::Transparent) {}

    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    void set(int x, int y, C c) {
        if (in(x, y)) px[static_cast<size_t>(y * w + x)] = c;
    }
    C get(int x, int y) const { return in(x, y) ? px[static_cast<size_t>(y * w + x)] : C::Transparent; }
    void blend(int x, int y, C c) {
        if (!in(x, y) || c.a == 0) return;
        C& d = px[static_cast<size_t>(y * w + x)];
        const float a = c.a / 255.f;
        const float da = d.a / 255.f;
        const float oa = a + da * (1.f - a);
        auto mix = [&](uint8_t s, uint8_t t) { return static_cast<uint8_t>((s * a + t * da * (1.f - a)) / oa); };
        d = C(mix(c.r, d.r), mix(c.g, d.g), mix(c.b, d.b), static_cast<uint8_t>(oa * 255.f));
    }
    void over(const Canvas& o) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) blend(x, y, o.get(x, y));
    }
    void rect(int x, int y, int rw, int rh, C c) {
        for (int j = y; j < y + rh; ++j)
            for (int i = x; i < x + rw; ++i) set(i, j, c);
    }
    void ellipse(float cx, float cy, float rx, float ry, C c) {
        for (int y = static_cast<int>(std::floor(cy - ry)); y <= static_cast<int>(std::ceil(cy + ry)); ++y)
            for (int x = static_cast<int>(std::floor(cx - rx)); x <= static_cast<int>(std::ceil(cx + rx)); ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - cx) / rx;
                const float dy = (static_cast<float>(y) + 0.5f - cy) / ry;
                if (dx * dx + dy * dy <= 1.f) set(x, y, c);
            }
    }
    void circle(float cx, float cy, float r, C c) { ellipse(cx, cy, r, r, c); }
    void line(int x0, int y0, int x1, int y1, C c) {
        const int dx = std::abs(x1 - x0);
        const int dy = -std::abs(y1 - y0);
        const int sx = x0 < x1 ? 1 : -1;
        const int sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (;;) {
            set(x0, y0, c);
            if (x0 == x1 && y0 == y1) break;
            const int e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x0 += sx;
            }
            if (e2 <= dx) {
                err += dx;
                y0 += sy;
            }
        }
    }
    void thick(float x0, float y0, float x1, float y1, float r, C c) {
        const float len = std::hypot(x1 - x0, y1 - y0);
        const int steps = std::max(1, static_cast<int>(len * 2.f));
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            circle(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, c);
        }
    }
    void tri(float ax, float ay, float bx, float by, float cx, float cy, C c) {
        auto edge = [](float x0, float y0, float x1, float y1, float x, float y) {
            return (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
        };
        const float area = edge(ax, ay, bx, by, cx, cy);
        if (area == 0.f) return;
        const int minx = static_cast<int>(std::floor(std::min({ax, bx, cx})));
        const int maxx = static_cast<int>(std::ceil(std::max({ax, bx, cx})));
        const int miny = static_cast<int>(std::floor(std::min({ay, by, cy})));
        const int maxy = static_cast<int>(std::ceil(std::max({ay, by, cy})));
        for (int y = miny; y <= maxy; ++y)
            for (int x = minx; x <= maxx; ++x) {
                const float px2 = static_cast<float>(x) + 0.5f;
                const float py2 = static_cast<float>(y) + 0.5f;
                const float w0 = edge(bx, by, cx, cy, px2, py2);
                const float w1 = edge(cx, cy, ax, ay, px2, py2);
                const float w2 = edge(ax, ay, bx, by, px2, py2);
                const bool inside = area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0);
                if (inside) set(x, y, c);
            }
    }
    void outline(C c) {
        const std::vector<C> src = px;
        auto solid = [&](int x, int y) { return in(x, y) && src[static_cast<size_t>(y * w + x)].a >= 128; };
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                if (solid(x, y)) continue;
                if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1)) set(x, y, c);
            }
    }
    void recolor(C team) {
        const C dark(static_cast<uint8_t>(team.r * 0.6f), static_cast<uint8_t>(team.g * 0.6f),
                     static_cast<uint8_t>(team.b * 0.6f));
        const C light(static_cast<uint8_t>(team.r + (255 - team.r) * 0.45f),
                      static_cast<uint8_t>(team.g + (255 - team.g) * 0.45f),
                      static_cast<uint8_t>(team.b + (255 - team.b) * 0.45f));
        for (C& p : px) {
            if (p == kT0) p = team;
            else if (p == kT1) p = dark;
            else if (p == kT2) p = light;
        }
    }
};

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
        c.rect(tx, ty + 4, 2, 3, kBrownD);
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

Canvas shoreArt(int dir) {
    Canvas c;
    const C rows[4] = {{214, 232, 236, 230}, {150, 196, 226, 170}, {96, 152, 210, 110}, {70, 128, 200, 50}};
    for (int a = 0; a < kTile; ++a) {
        const int off = ni(a, 0, 77, 2);
        for (int b = 0; b < 5; ++b) {
            const int r = b - off;
            if (r >= 4) continue;
            const C col = rows[std::max(0, r)];
            int x = a, y = b;
            if (dir == 1) {
                x = kTile - 1 - b;
                y = a;
            } else if (dir == 2) {
                y = kTile - 1 - b;
            } else if (dir == 3) {
                x = b;
                y = a;
            }
            c.set(x, y, col);
        }
    }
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
            c.circle(8.f, 8.f, 4.f, C::Transparent);
            c.rect(7, 0, 2, 16, {200, 40, 30});
            c.rect(0, 7, 16, 2, {200, 40, 30});
            c.rect(7, 7, 2, 2, C::Transparent);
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
        default:
            break;
    }
    return c;
}

// ------------------------------------------------------------------ units

void shadow(Canvas& c, float w = 11.f) { c.ellipse(16.f, 27.5f, w, 2.6f, C(0, 0, 0, 70)); }

void soldier(Canvas& c, int cx, bool bulky) {
    const int bw = bulky ? 8 : 6;
    const int bx = cx - bw / 2;
    c.rect(cx - 3, 20, 2, 6, kT1);
    c.rect(cx + 1, 20, 2, 6, kT1);
    c.rect(cx - 4, 26, 3, 1, kBlack);
    c.rect(cx + 1, 26, 3, 1, kBlack);
    c.rect(bx, 12, bw, 9, kT0);
    c.rect(bx, 12, 1, 9, kT2);
    c.rect(bx + bw - 1, 12, 1, 9, kT1);
    c.rect(bx, 18, bw, 1, kBrownD);
    c.circle(static_cast<float>(cx), 8.5f, 3.2f, kSkin);
    c.set(cx + 2, 8, kBlack);
    c.ellipse(static_cast<float>(cx), 6.4f, 4.1f, 2.6f, kT1);
    c.rect(cx - 4, 7, 9, 1, kT1);
}

void tracks(Canvas& c, int x0, int x1, int y) {
    c.rect(x0, y, x1 - x0, 6, kDark);
    c.circle(static_cast<float>(x0) + 0.5f, static_cast<float>(y) + 3.f, 3.f, kDark);
    c.circle(static_cast<float>(x1) - 0.5f, static_cast<float>(y) + 3.f, 3.f, kDark);
    for (int x = x0 + 1; x <= x1 - 1; x += 5) {
        c.circle(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 3.f, 1.9f, kMetalD);
        c.set(x, y + 2, kMetal);
    }
    c.rect(x0, y, x1 - x0, 1, {84, 84, 92});
}

void hull(Canvas& c, int x0, int x1, int y, int h) {
    c.rect(x0, y, x1 - x0, h, kT0);
    c.rect(x0, y, x1 - x0, 1, kT2);
    c.rect(x0, y + h - 1, x1 - x0, 1, kT1);
    c.tri(static_cast<float>(x1), static_cast<float>(y), static_cast<float>(x1) + 3.f, static_cast<float>(y + h),
          static_cast<float>(x1), static_cast<float>(y + h), kT1);
}

void wheel(Canvas& c, float x, float y, float r) {
    c.circle(x, y, r, kBlack);
    c.circle(x, y, r * 0.42f, kMetal);
}

Canvas unitArt(int type) {
    Canvas c;
    switch (type) {
        case U_Infantry:
            shadow(c, 8.f);
            soldier(c, 14, false);
            c.rect(10, 15, 3, 2, kBrown);   // stock
            c.rect(12, 14, 15, 2, kDark);   // rifle
            c.rect(25, 13, 1, 1, kDark);
            c.rect(14, 16, 3, 2, kSkin);    // hand
            break;
        case U_Recon:
            shadow(c, 13.f);
            c.rect(3, 15, 26, 6, kT0);
            c.rect(3, 15, 26, 1, kT2);
            c.rect(3, 20, 26, 1, kT1);
            c.rect(21, 12, 8, 4, kT0);
            c.rect(21, 12, 8, 1, kT2);
            c.thick(18.f, 8.f, 20.f, 13.f, 0.8f, kGlass);
            c.circle(13.f, 11.f, 2.6f, kSkin);
            c.ellipse(13.f, 9.4f, 3.f, 1.8f, kT1);
            c.rect(5, 9, 2, 6, kDark);       // gun post
            c.rect(3, 8, 9, 2, kDark);       // machine gun
            c.rect(11, 8, 2, 1, kBlack);
            wheel(c, 8.5f, 22.5f, 3.8f);
            wheel(c, 23.5f, 22.5f, 3.8f);
            break;
        case U_Bazooka:
            shadow(c, 8.f);
            soldier(c, 13, true);
            c.thick(5.f, 11.f, 25.f, 9.f, 2.1f, kMetalD);
            c.line(6, 10, 24, 8, kMetal);
            c.rect(24, 6, 4, 6, kDark);
            c.circle(5.f, 11.f, 2.2f, kBlack);
            c.rect(14, 12, 2, 3, kSkin);
            break;
        case U_Artillery:
            shadow(c, 13.f);
            tracks(c, 6, 26, 21);
            hull(c, 6, 23, 16, 5);
            c.rect(9, 11, 10, 5, kT0);
            c.rect(9, 11, 10, 1, kT2);
            c.thick(16.f, 13.f, 29.f, 4.f, 1.6f, kMetalD);
            c.line(17, 12, 28, 4, kMetal);
            c.rect(28, 2, 3, 3, kDark);
            break;
        case U_LightTank:
            shadow(c, 12.f);
            tracks(c, 6, 25, 21);
            hull(c, 6, 23, 16, 5);
            c.ellipse(14.f, 14.f, 5.5f, 3.2f, kT0);
            c.ellipse(12.5f, 13.f, 2.6f, 1.3f, kT2);
            c.rect(19, 13, 8, 2, kMetalD);
            c.rect(26, 12, 2, 4, kDark);
            break;
        case U_Rockets:
            shadow(c, 13.f);
            c.rect(3, 19, 26, 3, kDark);
            c.rect(21, 12, 8, 8, kT0);
            c.rect(21, 12, 8, 1, kT2);
            c.rect(24, 13, 4, 3, kGlass);
            c.rect(4, 16, 17, 3, kT1);
            c.thick(6.f, 14.f, 18.f, 6.f, 3.2f, kT0);
            c.thick(6.f, 14.f, 18.f, 6.f, 2.0f, kMetalD);
            for (int k = 0; k < 3; ++k) {
                const int y = 8 + k * 2;
                c.line(9, y + 3, 19, y - 3, kMetalL);
                c.set(19, y - 3, kRed);
                c.set(20, y - 3, kRed);
            }
            wheel(c, 8.f, 23.f, 3.f);
            wheel(c, 15.f, 23.f, 3.f);
            wheel(c, 25.f, 23.f, 3.f);
            break;
        case U_BattleTank:
            shadow(c, 13.f);
            tracks(c, 4, 27, 21);
            hull(c, 4, 25, 15, 6);
            c.rect(9, 10, 11, 5, kT0);
            c.rect(9, 10, 11, 1, kT2);
            c.rect(10, 9, 4, 1, kT1);
            c.rect(19, 11, 11, 2, kMetalD);
            c.rect(29, 10, 2, 4, kDark);
            c.rect(12, 8, 2, 2, kDark);
            break;
        case U_HeavyTank:
            shadow(c, 14.f);
            tracks(c, 3, 28, 21);
            c.rect(3, 19, 25, 2, kT1);  // side skirt
            hull(c, 3, 26, 13, 7);
            c.rect(7, 7, 14, 6, kT0);
            c.rect(7, 7, 14, 1, kT2);
            c.rect(7, 12, 14, 1, kT1);
            c.rect(20, 8, 9, 3, kMetalD);
            c.rect(20, 8, 9, 1, kMetal);
            c.rect(28, 7, 3, 5, kDark);
            c.rect(10, 5, 5, 2, kDark);
            c.set(16, 9, kT2);
            c.set(18, 9, kT2);
            break;
        default:
            break;
    }
    c.outline(kOutline);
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
    c.rect(x + w / 2, y + h - 2, 1, 2, kBrownD);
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
    c.rect(x + 1, top, 6, 4, kT0);
    c.rect(x + 1, top + 3, 6, 1, kT1);
    c.rect(x + 1, top, 6, 1, kT2);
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
            b.ellipse(16.f, 13.f, 6.f, 5.f, kT0);
            b.ellipse(14.5f, 11.5f, 2.5f, 1.8f, kT2);
            b.rect(10, 13, 13, 1, kT1);
            flag(b, 16, 0);
            b.rect(14, 21, 4, 3, kBrownD);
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
    image = sf::Image({1024, 1024}, C::Transparent);
    auto put = [&](const Canvas& c, int col, int row) {
        for (int y = 0; y < c.h; ++y)
            for (int x = 0; x < c.w; ++x)
                image.setPixel({static_cast<unsigned>(col * kTile + x), static_cast<unsigned>(row * kTile + y)}, c.get(x, y));
    };
    for (int f = 0; f < 2; ++f)
        for (int v = 0; v < 3; ++v) put(waterArt(v, f), f * 3 + v, 0);
    for (int v = 0; v < 4; ++v) {
        put(plains(v), 6 + v, 0);
        put(desert(v), 10 + v, 0);
    }
    for (int v = 0; v < 2; ++v) put(rocky(v), 14 + v, 0);
    for (int v = 0; v < 3; ++v) {
        put(forest(v), v, 1);
        put(hills(v), 3 + v, 1);
        put(mountains(v), 6 + v, 1);
    }
    for (int d = 0; d < 4; ++d) put(shoreArt(d), 9 + d, 1);
    for (int m = 0; m < 16; ++m) put(roadArt(m), m, 2);
    for (int i = 0; i < static_cast<int>(Icon::Count); ++i) {
        const Canvas ic = iconArt(static_cast<Icon>(i));
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                image.setPixel({static_cast<unsigned>((16 + i / 2) * kTile + (i % 2) * 16 + x), static_cast<unsigned>(2 * kTile + y)},
                               ic.get(x, y));
    }
    for (int f = 0; f < 4; ++f) put(explosionArt(f), f, 3);
    put(bunkerArt(), 4, 3);
    {
        Canvas wc;
        wc.rect(0, 0, kTile, kTile, C::White);
        put(wc, 31, 3);
    }
    for (int t = 0; t < U_Count; ++t) {
        const Canvas base = unitArt(t);
        for (int col = 0; col < kMaxPlayers; ++col) {
            Canvas c = base;
            c.recolor(kPlayerColors[col]);
            put(c, t, 4 + col);
        }
    }
    for (int size = 1; size <= 4; ++size) {
        const Canvas base = cityArt(size);
        for (int col = 0; col <= kMaxPlayers; ++col) {
            Canvas c = base;
            c.recolor(col < kMaxPlayers ? kPlayerColors[col] : kNeutralColor);
            put(c, size - 1, 12 + col);
        }
    }
    return atlas.loadFromImage(image);
}

static sf::IntRect cell(int col, int row) { return sf::IntRect({col * kTile, row * kTile}, {kTile, kTile}); }

sf::IntRect Art::water(int variant, int frame) const { return cell((frame & 1) * 3 + variant % 3, 0); }

sf::IntRect Art::base(Terrain t, int variant) const {
    switch (t) {
        case Terrain::Water: return water(variant, 0);
        case Terrain::Desert: return cell(10 + variant % 4, 0);
        case Terrain::Mountains: return cell(14 + variant % 2, 0);
        default: return cell(6 + variant % 4, 0);
    }
}

sf::IntRect Art::feature(Terrain t, int variant) const {
    switch (t) {
        case Terrain::Forest: return cell(variant % 3, 1);
        case Terrain::Hills: return cell(3 + variant % 3, 1);
        case Terrain::Mountains: return cell(6 + variant % 3, 1);
        default: return sf::IntRect({0, 0}, {0, 0});
    }
}

sf::IntRect Art::shore(int dir) const { return cell(9 + (dir & 3), 1); }
sf::IntRect Art::road(int mask) const { return cell(mask & 15, 2); }
sf::IntRect Art::unit(int type, int color) const { return cell(type, 4 + color); }
sf::IntRect Art::city(int size, int color) const {
    return cell(std::clamp(size, 1, 4) - 1, 12 + (color < 0 || color >= kMaxPlayers ? kMaxPlayers : color));
}
sf::IntRect Art::bunker() const { return cell(4, 3); }
sf::IntRect Art::icon(Icon i) const {
    const int k = static_cast<int>(i);
    return sf::IntRect({(16 + k / 2) * kTile + (k % 2) * 16, 2 * kTile}, {16, 16});
}
sf::IntRect Art::buildingIcon(int b) const {
    static const Icon map[B_Count] = {Icon::Factory, Icon::Bank, Icon::University, Icon::Bunker, Icon::Hospital};
    return icon(map[std::clamp(b, 0, B_Count - 1)]);
}
sf::IntRect Art::explosion(int frame) const { return cell(std::clamp(frame, 0, 3), 3); }
sf::IntRect Art::white() const { return sf::IntRect({31 * kTile + 8, 3 * kTile + 8}, {1, 1}); }

}  // namespace im
