#pragma once
// All game art is drawn procedurally into one texture atlas at startup.

#include <SFML/Graphics.hpp>

#include "actors/city/BuildingType.hpp"
#include "actors/units/UnitType.hpp"
#include "core/Constants.hpp"
#include "world/Terrain.hpp"

namespace im {

constexpr int kTile = 32;

extern const sf::Color kPlayerColors[kMaxPlayers];
inline const sf::Color kNeutralColor{178, 178, 178};

enum class Icon : int { Money, Research, Defense, Factory, Bank, University, Bunker, Hospital, Move, Attack, Range, Star, Count };

class Art {
public:
    bool build();

    sf::IntRect water(int variant, int frame) const;
    sf::IntRect base(Terrain t, int variant) const;
    sf::IntRect feature(Terrain t, int variant) const;  // size 0 if the terrain has no overlay
    sf::IntRect shore(int dir) const;                   // 0 N, 1 E, 2 S, 3 W
    sf::IntRect road(int mask) const;                   // bit d = connects towards kDirs4[d]
    sf::IntRect unit(int type, int color) const;
    sf::IntRect city(int size, int color) const;  // color -1 = neutral
    sf::IntRect bunker() const;                   // sandbags drawn over a city
    sf::IntRect icon(Icon i) const;               // 16x16
    sf::IntRect buildingIcon(int b) const;        // 16x16
    sf::IntRect explosion(int frame) const;       // 4 frames
    sf::IntRect white() const;                    // a 1x1 white texel for solid fills

    sf::Texture atlas;
    sf::Image image;
};

}  // namespace im
