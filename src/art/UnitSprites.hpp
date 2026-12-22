#pragma once
// Pieces the unit sprites are built from. Each unit class draws itself in its paint() with these
// and the Canvas shapes. Team-coloured parts use palette::kTeam*; the atlas recolours them per player.

#include "art/Canvas.hpp"

namespace im::sprite {

void shadow(Canvas& c, float width = 11.f);         // the oval shadow under a unit
void soldier(Canvas& c, int centerX, bool bulky);   // a standing soldier, helmet to boots
void tracks(Canvas& c, int x0, int x1, int y);      // a tank track from x0 to x1, 6 pixels tall
void hull(Canvas& c, int x0, int x1, int y, int h); // a team-coloured hull with a sloped front
void wheel(Canvas& c, float x, float y, float r);   // a tyre with a hub

}  // namespace im::sprite
