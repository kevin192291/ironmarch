#include "art/UnitSprites.hpp"

#include "art/Palette.hpp"

namespace im::sprite {

using namespace palette;

void shadow(Canvas& c, float width) { c.ellipse(16.f, 27.5f, width, 2.6f, Rgba(0, 0, 0, 70)); }

void soldier(Canvas& c, int cx, bool bulky) {
    const int bw = bulky ? 8 : 6;
    const int bx = cx - bw / 2;
    c.rect(cx - 3, 20, 2, 6, kTeamDark);
    c.rect(cx + 1, 20, 2, 6, kTeamDark);
    c.rect(cx - 4, 26, 3, 1, kBlack);
    c.rect(cx + 1, 26, 3, 1, kBlack);
    c.rect(bx, 12, bw, 9, kTeam);
    c.rect(bx, 12, 1, 9, kTeamLight);
    c.rect(bx + bw - 1, 12, 1, 9, kTeamDark);
    c.rect(bx, 18, bw, 1, kBrownDark);
    c.circle(static_cast<float>(cx), 8.5f, 3.2f, kSkin);
    c.set(cx + 2, 8, kBlack);
    c.ellipse(static_cast<float>(cx), 6.4f, 4.1f, 2.6f, kTeamDark);
    c.rect(cx - 4, 7, 9, 1, kTeamDark);
}

void tracks(Canvas& c, int x0, int x1, int y) {
    c.rect(x0, y, x1 - x0, 6, kDark);
    c.circle(static_cast<float>(x0) + 0.5f, static_cast<float>(y) + 3.f, 3.f, kDark);
    c.circle(static_cast<float>(x1) - 0.5f, static_cast<float>(y) + 3.f, 3.f, kDark);
    for (int x = x0 + 1; x <= x1 - 1; x += 5) {
        c.circle(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 3.f, 1.9f, kMetalDark);
        c.set(x, y + 2, kMetal);
    }
    c.rect(x0, y, x1 - x0, 1, {84, 84, 92});
}

void hull(Canvas& c, int x0, int x1, int y, int h) {
    c.rect(x0, y, x1 - x0, h, kTeam);
    c.rect(x0, y, x1 - x0, 1, kTeamLight);
    c.rect(x0, y + h - 1, x1 - x0, 1, kTeamDark);
    c.tri(static_cast<float>(x1), static_cast<float>(y), static_cast<float>(x1) + 3.f, static_cast<float>(y + h),
          static_cast<float>(x1), static_cast<float>(y + h), kTeamDark);
}

void wheel(Canvas& c, float x, float y, float r) {
    c.circle(x, y, r, kBlack);
    c.circle(x, y, r * 0.42f, kMetal);
}

}  // namespace im::sprite
