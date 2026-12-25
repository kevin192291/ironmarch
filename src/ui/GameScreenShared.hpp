#pragma once
// Shared by the parts of the game screen: layout sizes, and where tiles are in world pixels.

#include <cmath>
#include <string>

#include <SFML/Graphics.hpp>

#include "ui/Art.hpp"
#include "game/Game.hpp"

namespace im::screen {

inline constexpr float kTopH = 22.f;
inline constexpr float kSideW = 212.f;
inline constexpr float kStatusH = 18.f;
inline constexpr float kT = static_cast<float>(kTile);
inline const sf::Color kOcean{30, 66, 132};

using K = sf::Keyboard::Key;

inline std::string plus(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }

inline sf::Color msgColor(MsgKind k) {
    switch (k) {
        case MsgKind::Good: return {0, 110, 0};
        case MsgKind::Bad: return {170, 0, 0};
        case MsgKind::Combat: return {130, 50, 0};
        case MsgKind::Research: return {0, 0, 150};
        case MsgKind::City: return {0, 90, 110};
        default: return {0, 0, 0};
    }
}

inline sf::Vector2f at(P p) { return {static_cast<float>(p.x) * kT, static_cast<float>(p.y) * kT}; }

inline sf::Vector2f tileCenter(P p) { return at(p) + sf::Vector2f{kT / 2.f, kT / 2.f}; }

// The flight of a shell from a to b, for s from 0 to 1: an arc, higher for longer shots.
inline sf::Vector2f arcPoint(sf::Vector2f a, sf::Vector2f b, float s, float lift = 1.f) {
    const float h = (6.f + std::hypot(b.x - a.x, b.y - a.y) * 0.3f) * lift;
    return a + (b - a) * s - sf::Vector2f{0.f, h * 4.f * s * (1.f - s)};
}

}  // namespace im::screen
