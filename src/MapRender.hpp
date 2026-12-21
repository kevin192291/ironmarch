#pragma once

#include <SFML/Graphics.hpp>

#include "Art.hpp"
#include "Map.hpp"

namespace im {

void addQuad(sf::VertexArray& va, sf::Vector2f pos, sf::Vector2f size, sf::IntRect src, sf::Color col = sf::Color::White);
void addSolid(sf::VertexArray& va, const Art& art, sf::FloatRect r, sf::Color col);

// Terrain for one tile (base, shoreline, road, feature) drawn at `at`, `scale` pixels per atlas pixel.
void addTerrainTile(sf::VertexArray& va, const Art& art, const Map& map, P p, sf::Vector2f at, float time, float scale = 1.f);

}  // namespace im
