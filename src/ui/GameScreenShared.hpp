#pragma once
// Shared by the GameScreen source files (GameScreen*.cpp) only: layout sizes and small drawing helpers.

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

inline void addLine(sf::VertexArray& va, const Art& art, sf::Vector2f a, sf::Vector2f b, float th, sf::Color col) {
    const sf::Vector2f d = b - a;
    const float len = std::hypot(d.x, d.y);
    if (len < 0.01f) return;
    const sf::Vector2f n{-d.y / len * th / 2.f, d.x / len * th / 2.f};
    const sf::IntRect w = art.white();
    const sf::Vector2f uv{static_cast<float>(w.position.x) + 0.5f, static_cast<float>(w.position.y) + 0.5f};
    const sf::Vertex v[4] = {{a + n, col, uv}, {b + n, col, uv}, {b - n, col, uv}, {a - n, col, uv}};
    va.append(v[0]);
    va.append(v[1]);
    va.append(v[2]);
    va.append(v[0]);
    va.append(v[2]);
    va.append(v[3]);
}

// A unit type's name for n of them: "Artillery" and "Infantry" stay as they are; "Light Tank" becomes "Light Tanks".
inline std::string plural(int type, int n) {
    std::string s = unitKind(type).name();
    if (n != 1 && !s.empty() && s.back() != 'y') s += 's';
    return s;
}

}  // namespace im::screen
