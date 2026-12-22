#include "art/Canvas.hpp"

#include <algorithm>
#include <cmath>

#include "art/Palette.hpp"

namespace im {

Canvas::Canvas(int width, int height) : w_(width), h_(height), px_(static_cast<size_t>(width * height), kTransparent) {}

void Canvas::set(int x, int y, Rgba c) {
    if (contains(x, y)) px_[static_cast<size_t>(y * w_ + x)] = c;
}

Rgba Canvas::get(int x, int y) const { return contains(x, y) ? px_[static_cast<size_t>(y * w_ + x)] : kTransparent; }

void Canvas::blend(int x, int y, Rgba c) {
    if (!contains(x, y) || c.a == 0) return;
    Rgba& d = px_[static_cast<size_t>(y * w_ + x)];
    const float a = c.a / 255.f;
    const float da = d.a / 255.f;
    const float oa = a + da * (1.f - a);
    auto mix = [&](uint8_t s, uint8_t t) { return static_cast<uint8_t>((s * a + t * da * (1.f - a)) / oa); };
    d = Rgba(mix(c.r, d.r), mix(c.g, d.g), mix(c.b, d.b), static_cast<uint8_t>(oa * 255.f));
}

void Canvas::over(const Canvas& o) {
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) blend(x, y, o.get(x, y));
}

void Canvas::rect(int x, int y, int rw, int rh, Rgba c) {
    for (int j = y; j < y + rh; ++j)
        for (int i = x; i < x + rw; ++i) set(i, j, c);
}

void Canvas::ellipse(float cx, float cy, float rx, float ry, Rgba c) {
    for (int y = static_cast<int>(std::floor(cy - ry)); y <= static_cast<int>(std::ceil(cy + ry)); ++y)
        for (int x = static_cast<int>(std::floor(cx - rx)); x <= static_cast<int>(std::ceil(cx + rx)); ++x) {
            const float dx = (static_cast<float>(x) + 0.5f - cx) / rx;
            const float dy = (static_cast<float>(y) + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1.f) set(x, y, c);
        }
}

void Canvas::line(int x0, int y0, int x1, int y1, Rgba c) {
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

void Canvas::thick(float x0, float y0, float x1, float y1, float r, Rgba c) {
    const float len = std::hypot(x1 - x0, y1 - y0);
    const int steps = std::max(1, static_cast<int>(len * 2.f));
    for (int i = 0; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        circle(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, c);
    }
}

void Canvas::tri(float ax, float ay, float bx, float by, float cx, float cy, Rgba c) {
    auto edge = [](float x0, float y0, float x1, float y1, float x, float y) { return (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0); };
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

void Canvas::outline(Rgba c) {
    const std::vector<Rgba> src = px_;
    auto solid = [&](int x, int y) { return contains(x, y) && src[static_cast<size_t>(y * w_ + x)].a >= 128; };
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            if (solid(x, y)) continue;
            if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1)) set(x, y, c);
        }
}

void Canvas::recolor(Rgba team) {
    const Rgba dark(static_cast<uint8_t>(team.r * 0.6f), static_cast<uint8_t>(team.g * 0.6f), static_cast<uint8_t>(team.b * 0.6f));
    const Rgba light(static_cast<uint8_t>(team.r + (255 - team.r) * 0.45f), static_cast<uint8_t>(team.g + (255 - team.g) * 0.45f),
                     static_cast<uint8_t>(team.b + (255 - team.b) * 0.45f));
    for (Rgba& p : px_) {
        if (p == palette::kTeam) p = team;
        else if (p == palette::kTeamDark) p = dark;
        else if (p == palette::kTeamLight) p = light;
    }
}

}  // namespace im
