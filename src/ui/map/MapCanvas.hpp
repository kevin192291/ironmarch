#pragma once
// MapCanvas: the picture the map is drawn on, in world pixels (32 to a tile). Only the tiles in view
// are on it. Shapes are collected in a Batch and drawn together, which is far faster than one by one.

#include <memory>
#include <string>

#include <SFML/Graphics.hpp>

#include "core/Geometry.hpp"

namespace im {

class Art;
class MapCamera;

struct Batch : sf::VertexArray {
    Batch() : sf::VertexArray(sf::PrimitiveType::Triangles) {}
};

class MapCanvas {
public:
    MapCanvas(const Art& art, const MapCamera& camera, const sf::Font& font);

    bool begin();  // clears it, sized for what the camera shows. False if there is no memory for it.
    void draw(const Batch& batch);
    void draw(const sf::Drawable& thing) { picture_->draw(thing); }
    void end() { picture_->display(); }
    void copyTo(sf::RenderTarget& target) const;  // where the camera says, in the target's pixels

    const Art& art() const { return art_; }
    const MapCamera& camera() const { return camera_; }
    bool showsDetail() const;
    float pixel() const;  // one pixel of the picture, in world pixels (at least 1)

    // ---- shapes added to a batch
    void frameTile(Batch& batch, P tile, sf::Color c, float thickness) const;
    void line(Batch& batch, sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color c) const;
    void fill(Batch& batch, sf::FloatRect r, sf::Color c) const;
    void fillAround(Batch& batch, P lo, P hi, sf::Color c) const;  // all the map in view except a box of tiles
    void outline(Batch& batch, P tile, int side, sf::Color c) const;  // the edge of a tile towards kDirs4[side]
    // A ring with four hairs.
    void crosshair(Batch& batch, sf::Vector2f center, float radius, sf::Color c) const;

    // ---- text, drawn at once
    void text(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color c, bool center, float outline = 0.f);
    void letter(const std::string& s, sf::Vector2f middle, float size, sf::Color c);  // exactly centred

private:
    const Art& art_;
    const MapCamera& camera_;
    std::unique_ptr<sf::RenderTexture> picture_;
    sf::Text text_;
};

}  // namespace im
