#pragma once
// All game art is drawn procedurally into one texture atlas at startup.

#include <SFML/Graphics.hpp>

#include "art/Icon.hpp"
#include "actors/city/BuildingType.hpp"
#include "actors/units/UnitType.hpp"
#include "core/Constants.hpp"
#include "world/Mine.hpp"
#include "world/Terrain.hpp"

namespace im {

constexpr int kTile = 32;

// The colour of each player colour number. There are kPlayerColorCount of them; higher numbers start again.
struct PlayerColors {
    sf::Color operator[](int color) const;
};
inline constexpr PlayerColors kPlayerColors;
inline const sf::Color kNeutralColor{178, 178, 178};

class Art {
public:
    bool build();

    sf::IntRect water(int variant, int frame) const;
    sf::IntRect base(Terrain t, int variant) const;
    sf::IntRect feature(Terrain t, int variant) const;  // size 0 if the terrain has no overlay
    // Where two kinds of ground meet, the stronger one spills over the edge with a ragged fringe, so the
    // land does not look like a chessboard. Side 0-3: towards kDirs4[side]; 4-7: the corner NE, SE, SW, NW.
    sf::IntRect fringe(Terrain t, int side, int variant) const;
    static int groundRank(Terrain t);         // higher spills over lower; water is lowest
    sf::IntRect shore(int side, int variant) const;  // surf along land, as the fringe of the same variant
    sf::IntRect bridge(int mask) const;       // like road(), drawn over water
    sf::IntRect mine(MineKind k, bool open) const;
    sf::IntRect road(int mask) const;                   // bit d = connects towards kDirs4[d]
    sf::IntRect unit(int type, int color) const;
    sf::Image appIcon() const;  // the small tank: for the window, and the application menu
    sf::IntRect city(int size, int color) const;  // color -1 = neutral
    sf::IntRect bunker() const;                   // sandbags drawn over a city
    sf::IntRect icon(Icon i) const;               // 16x16
    sf::IntRect buildingIcon(int b) const;        // 16x16
    sf::IntRect explosion(int frame) const;       // 4 frames
    sf::IntRect white() const;                    // a 1x1 white texel for solid fills

    // A tile set (tileSetPath()) replaces the pictures of the land, cities, mines and most units. Its tiles are
    // numbered from 0, 20 to a row; MapRender.cpp knows which is which.
    bool hasSet() const { return set_; }
    sf::IntRect setTile(int index) const;
    // The same without the ground around it: edges of rock (16-29) and snow (77-90), and roads (30-40).
    sf::IntRect setCut(int index) const;
    sf::IntRect setCoast(int index, bool snow) const;  // a coast (48-59) of sand, or of snow
    // Any city in the set's pictures; `ground` is Plains, Forest, Desert or Snow.
    sf::IntRect setCity(Terrain ground, int size, int color) const;
    sf::Color mapColor(Terrain t, sf::Color ownColor) const;  // in the overview

    sf::Texture atlas;
    sf::Image image;

private:
    bool loadSet(const std::string& path);
    bool set_ = false;
};

}  // namespace im
