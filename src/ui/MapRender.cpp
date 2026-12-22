#include "ui/MapRender.hpp"

namespace im {

void addQuad(sf::VertexArray& va, sf::Vector2f p, sf::Vector2f s, sf::IntRect src, sf::Color c) {
    const float u0 = static_cast<float>(src.position.x);
    const float v0 = static_cast<float>(src.position.y);
    const float u1 = u0 + static_cast<float>(src.size.x);
    const float v1 = v0 + static_cast<float>(src.size.y);
    const sf::Vertex a{p, c, {u0, v0}};
    const sf::Vertex b{{p.x + s.x, p.y}, c, {u1, v0}};
    const sf::Vertex d{{p.x, p.y + s.y}, c, {u0, v1}};
    const sf::Vertex e{{p.x + s.x, p.y + s.y}, c, {u1, v1}};
    va.append(a);
    va.append(b);
    va.append(d);
    va.append(b);
    va.append(e);
    va.append(d);
}

void addSolid(sf::VertexArray& va, const Art& art, sf::FloatRect r, sf::Color col) {
    const sf::IntRect w = art.white();
    const sf::Vector2f uv{static_cast<float>(w.position.x) + 0.5f, static_cast<float>(w.position.y) + 0.5f};
    const sf::Vertex a{r.position, col, uv};
    const sf::Vertex b{{r.position.x + r.size.x, r.position.y}, col, uv};
    const sf::Vertex d{{r.position.x, r.position.y + r.size.y}, col, uv};
    const sf::Vertex e{{r.position.x + r.size.x, r.position.y + r.size.y}, col, uv};
    va.append(a);
    va.append(b);
    va.append(d);
    va.append(b);
    va.append(e);
    va.append(d);
}

void addTerrainTile(sf::VertexArray& va, const Art& art, const Map& map, P p, sf::Vector2f at, float time, float scale) {
    const Tile& t = map.at(p);
    const int v = static_cast<int>(hash2(p.x, p.y, 7) % 12u);
    const float k = static_cast<float>(kTile) * scale;
    const sf::Vector2f s{k, k};
    if (t.terrain == Terrain::Water) {
        const int frame = (static_cast<int>(time * 1.5f) + p.x * 3 + p.y) & 1;
        addQuad(va, at, s, art.water(v, frame));
        for (int d = 0; d < 4; ++d)
            if (map.isLand(p + kDirs4[d])) addQuad(va, at, s, art.shore(d));
        return;
    }
    addQuad(va, at, s, art.base(t.terrain, v));
    if (t.road) {
        addQuad(va, at, s, art.road(map.roadMask(p)));
        return;  // roads clear the trees and hills they run through
    }
    if (t.city >= 0) return;
    const sf::IntRect f = art.feature(t.terrain, v);
    if (f.size.x > 0) addQuad(va, at, s, f);
}

}  // namespace im
