#pragma once
// A small pixel canvas for drawing sprites in code. It uses no graphics library: the screen
// copies finished canvases into its texture atlas (ui/Art.cpp). Units draw themselves on one
// (see Unit::paint), so a unit's look lives in its own class.

#include <cstdint>
#include <vector>

namespace im {

// One pixel: red, green, blue and alpha (0 = see-through).
struct Rgba {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    constexpr Rgba() = default;
    constexpr Rgba(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255) : r(red), g(green), b(blue), a(alpha) {}
    constexpr bool operator==(const Rgba&) const = default;
};

inline constexpr Rgba kTransparent{0, 0, 0, 0};
inline constexpr Rgba kWhite{255, 255, 255};

// Sprites are one map tile: 32 x 32 pixels.
inline constexpr int kSpriteSize = 32;

class Canvas {
public:
    explicit Canvas(int width = kSpriteSize, int height = kSpriteSize);

    int width() const { return w_; }
    int height() const { return h_; }
    bool contains(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }

    void set(int x, int y, Rgba c);
    Rgba get(int x, int y) const;
    void blend(int x, int y, Rgba c);  // alpha-blend c over the pixel
    void over(const Canvas& o);        // alpha-blend a whole canvas of the same size

    // Shapes. Coordinates are pixels; floats allow half-pixel centres.
    void rect(int x, int y, int rw, int rh, Rgba c);
    void ellipse(float cx, float cy, float rx, float ry, Rgba c);
    void circle(float cx, float cy, float r, Rgba c) { ellipse(cx, cy, r, r, c); }
    void line(int x0, int y0, int x1, int y1, Rgba c);
    void thick(float x0, float y0, float x1, float y1, float r, Rgba c);  // a line r pixels thick
    void tri(float ax, float ay, float bx, float by, float cx, float cy, Rgba c);

    // A one-pixel border around everything drawn so far (sprites get a dark outline).
    void outline(Rgba c);
    // Replaces the team marker colours (palette kTeam, kTeamDark, kTeamLight) with shades of `team`.
    void recolor(Rgba team);

private:
    int w_;
    int h_;
    std::vector<Rgba> px_;
};

}  // namespace im
