#pragma once
// The colours sprites are drawn with.

#include "art/Canvas.hpp"

namespace im::palette {

// Team markers: sprites are drawn in these, and Canvas::recolor swaps them for each player's colour.
inline constexpr Rgba kTeam{255, 0, 255};
inline constexpr Rgba kTeamDark{160, 0, 160};
inline constexpr Rgba kTeamLight{255, 150, 255};

inline constexpr Rgba kOutline{20, 18, 24};
inline constexpr Rgba kSkin{236, 196, 160};
inline constexpr Rgba kMetal{150, 154, 162};
inline constexpr Rgba kMetalDark{96, 100, 110};
inline constexpr Rgba kMetalLight{204, 208, 214};
inline constexpr Rgba kDark{56, 56, 62};
inline constexpr Rgba kBlack{26, 26, 30};
inline constexpr Rgba kBrown{134, 88, 50};
inline constexpr Rgba kBrownDark{92, 58, 30};
inline constexpr Rgba kGlass{130, 220, 255};
inline constexpr Rgba kRed{220, 50, 30};

}  // namespace im::palette
