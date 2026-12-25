#include "ui/MapRender.hpp"

#include <algorithm>
#include <array>

#include "core/Random.hpp"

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

namespace {

// ---- drawing with a tile set
//
// The set has one picture for each way a patch of ground can end: a side, an outer corner (two sides) or an inner
// corner (only the diagonal). Where a patch is one tile wide none of them fits: that tile is put together from
// quarters, each looking at the three neighbours it touches.

struct Edges {
    int side[4];                // the other ground lies to the N, E, S, W
    int outer[4], inner[4];     // to the NE, SE, SW, NW
};
// Coasts are drawn on the land; the other ground is the water.
constexpr Edges kCoastGrass{{58, 52, 59, 53}, {54, 55, 56, 57}, {48, 51, 50, 49}};
constexpr Edges kCoastForest{{123, 117, 124, 118}, {119, 120, 121, 122}, {113, 116, 115, 114}};
constexpr Edges kForest{{14, 3, 15, 2}, {13, 7, 9, 11}, {8, 10, 12, 6}};
constexpr Edges kRock{{25, 26, 24, 27}, {18, 20, 19, 17}, {16, 21, 22, 23}};
constexpr Edges kSand{{68, 65, 69, 64}, {67, 72, 74, 76}, {73, 75, 66, 71}};
constexpr Edges kSnow{{79, 81, 78, 80}, {87, 83, 85, 89}, {86, 90, 88, 84}};

// Roads by mask (bit d = connects towards kDirs4[d]).
constexpr int kRoadGrass[16] = {36, 35, 30, 34, 35, 35, 33, 40, 30, 31, 30, 37, 32, 39, 38, 36};
constexpr int kRoadForest[16] = {100, 98, 99, 96, 98, 98, 94, 104, 99, 97, 99, 101, 95, 103, 102, 100};
constexpr int kRoadSnow[16] = {139, 138, 133, 137, 138, 138, 136, 143, 133, 134, 133, 140, 135, 142, 141, 139};
constexpr int kRoadSand = 11;  // the same order, this many further on

// The ground a tile shows: Water, Plains, Forest, Mountains, Desert or Snow.
Terrain shownGround(const Map& map, P p) {
    const Tile& t = map.at(p);
    if (t.terrain == Terrain::Hills || t.terrain == Terrain::Swamp) return Terrain::Plains;
    if (t.terrain != Terrain::Plains || (!t.road && t.city < 0)) return t.terrain;
    int trees = 0;  // roads and cities in a wood are drawn with trees around them
    for (P d : kDirs8) trees += map.inBounds(p + d) && map.at(p + d).terrain == Terrain::Forest ? 1 : 0;
    return trees >= 4 ? Terrain::Forest : Terrain::Plains;
}

sf::IntRect quarter(sf::IntRect r, int x, int y) { return {{r.position.x + x * kTile / 2, r.position.y + y * kTile / 2}, {kTile / 2, kTile / 2}}; }

void addSetTile(sf::VertexArray& va, const Art& art, const Map& map, P p, sf::Vector2f at, sf::Vector2f s) {
    const Tile& t = map.at(p);
    const Terrain g = shownGround(map, p);
    const int odd = (p.x + p.y) & 1;
    const uint32_t luck = hash2(p.x, p.y, 91);
    const int whole[] = {60 + 2 * odd, odd, 4 + odd, odd, 28 + odd, 63, odd, 77};  // by Terrain
    if (g == Terrain::Water) {
        addQuad(va, at, s, art.setTile(whole[0]));
        if (t.road) {
            const int m = map.roadMask(p);
            addQuad(va, at, s, art.setTile((m & 10) && (m & 5) ? 44 : m & 10 ? 46 : 42));
        } else if (luck % 90 < 2) {
            bool open = true;
            for (P d : kDirs8) open = open && (!map.inBounds(p + d) || (map.at(p + d).terrain == Terrain::Water && !map.at(p + d).road));
            if (open) addQuad(va, at, s, art.setTile(luck % 90 == 0 ? 129 : 61));  // a whale, rocks
        }
        return;
    }

    std::array<Terrain, 8> around;  // the sides, then the corners NE, SE, SW, NW
    for (int k = 0; k < 8; ++k) {
        const P q = p + (k < 4 ? kDirs4[k] : kDirs4[k == 4 || k == 7 ? 0 : 2] + kDirs4[k < 6 ? 1 : 3]);
        around[static_cast<size_t>(k)] = map.inBounds(q) ? shownGround(map, q) : g;
    }
    const auto wooded = [](Terrain o) { return o == Terrain::Forest || o == Terrain::Mountains || o == Terrain::Snow; };
    const auto edgeOf = [](const Edges& e, int shape) { return shape < 4 ? e.side[shape] : shape < 8 ? e.outer[shape - 4] : e.inner[shape - 8]; };
    // Draws the edge towards the neighbours that differ: put(shape, which quarter or -1 for the whole tile, the
    // ground there). False if none differs.
    const auto edges = [&](auto differs, auto put) {
        std::array<bool, 8> d;
        for (size_t k = 0; k < 8; ++k) d[k] = differs(around[k]);
        const int sides = d[0] + d[1] + d[2] + d[3];
        if (sides == 1) {
            const int k = d[0] ? 0 : d[1] ? 1 : d[2] ? 2 : 3;
            put(k, -1, around[static_cast<size_t>(k)]);
        } else if (sides == 2 && d[0] != d[2]) {
            const int k = d[0] ? (d[1] ? 0 : 3) : (d[1] ? 1 : 2);
            put(4 + k, -1, around[d[0] ? 0 : 2]);
        } else if (sides == 0) {
            for (int k = 4; k < 8; ++k)
                if (d[static_cast<size_t>(k)]) {
                    put(4 + k, -1, around[static_cast<size_t>(k)]);
                    return true;
                }
            return false;
        } else {
            for (int k = 0; k < 4; ++k) {  // the quarters NE, SE, SW, NW
                const int v = k == 0 || k == 3 ? 0 : 2, h = k < 2 ? 1 : 3;
                const bool dv = d[static_cast<size_t>(v)], dh = d[static_cast<size_t>(h)];
                put(dv && dh ? 4 + k : dv ? v : h, k, around[static_cast<size_t>(dv ? v : h)]);
            }
        }
        return true;
    };
    const sf::Vector2f half{s.x / 2.f, s.y / 2.f};
    const auto draw = [&](sf::IntRect r, int q) {
        if (q < 0) {
            addQuad(va, at, s, r);
            return;
        }
        const int x = q < 2 ? 1 : 0, y = q == 1 || q == 2 ? 1 : 0;
        addQuad(va, at + sf::Vector2f{static_cast<float>(x) * half.x, static_cast<float>(y) * half.y}, half, quarter(r, x, y));
    };

    const int m = t.road ? map.roadMask(p) : 0;
    if (t.road) {  // the ramp of a bridge
        const auto bridge = [&](int d) { return map.isBridge(p + kDirs4[d]); };
        const int ramp = m == 5 ? (bridge(0) ? 41 : bridge(2) ? 43 : -1) : m == 10 ? (bridge(1) ? 45 : bridge(3) ? 47 : -1) : -1;
        if (ramp >= 0) {
            addQuad(va, at, s, art.setTile(ramp));
            return;
        }
    }

    // A coast; where other ground meets it as well, grass goes between them.
    bool pure = true;
    for (Terrain o : around) pure = pure && (o == g || o == Terrain::Water || (g == Terrain::Forest && wooded(o)));
    bool edge = edges([](Terrain o) { return o == Terrain::Water; }, [&](int shape, int q, Terrain) {
        if (pure && (g == Terrain::Desert || g == Terrain::Snow)) draw(art.setCoast(edgeOf(kCoastGrass, shape), g == Terrain::Snow), q);
        else draw(art.setTile(edgeOf(pure && g == Terrain::Forest ? kCoastForest : kCoastGrass, shape)), q);
    });
    if (!edge && g == Terrain::Forest)
        edge = edges([](Terrain o) { return o == Terrain::Plains || o == Terrain::Desert; }, [&](int shape, int q, Terrain) { draw(art.setTile(edgeOf(kForest, shape)), q); });
    else if (!edge && g == Terrain::Desert)
        edge = edges([](Terrain o) { return o != Terrain::Desert; }, [&](int shape, int q, Terrain) { draw(art.setTile(edgeOf(kSand, shape)), q); });
    else if (!edge && g != Terrain::Plains)
        edge = edges([&](Terrain o) { return o != g; }, [&](int shape, int q, Terrain o) {
            const int tile = edgeOf(g == Terrain::Snow ? kSnow : kRock, shape);
            if (!wooded(o)) draw(art.setTile(odd), q);
            draw(wooded(o) ? art.setTile(tile) : art.setCut(tile), q);
        });

    if (t.road) {
        if (edge) addQuad(va, at, s, art.setCut(kRoadGrass[m]));
        else addQuad(va, at, s, art.setTile(g == Terrain::Forest ? kRoadForest[m] : g == Terrain::Snow ? kRoadSnow[m] : g == Terrain::Desert ? kRoadSnow[m] + kRoadSand : kRoadGrass[m]));
        return;
    }
    const bool bare = t.city < 0 && t.mine < 0;
    const bool farm = bare && map.inBounds(p + P{-1, 0}) && map.at(p + P{-1, 0}).city >= 0 && luck % 5 < 2;  // beside a city
    if (!edge) {
        int tile = whole[static_cast<int>(g)];
        if (farm && t.terrain == Terrain::Plains) tile = 125;
        else if (farm && t.terrain == Terrain::Forest) tile = 126;
        else if (bare && t.terrain == Terrain::Plains && luck % 32 < 2) tile = luck % 32 == 0 ? 155 : 159;  // stones, a bush
        addQuad(va, at, s, art.setTile(tile), t.terrain == Terrain::Swamp ? sf::Color(200, 210, 185) : sf::Color::White);
    }
    if (bare && !edge && (t.terrain == Terrain::Hills || t.terrain == Terrain::Swamp)) addQuad(va, at, s, art.feature(t.terrain, static_cast<int>(luck % 12)));
}

}  // namespace

void addCity(sf::VertexArray& va, const Art& art, const Map& map, P p, int size, int color, sf::Vector2f at, float scale) {
    const float k = static_cast<float>(kTile) * scale;
    addQuad(va, at, {k, k}, art.hasSet() ? art.setCity(shownGround(map, p), size, color) : art.city(size, color));
}

void addTerrainTile(sf::VertexArray& va, const Art& art, const Map& map, P p, sf::Vector2f at, float time, float scale) {
    const Tile& t = map.at(p);
    const int v = static_cast<int>(hash2(p.x, p.y, 7) % 12u);
    const float k = static_cast<float>(kTile) * scale;
    const sf::Vector2f s{k, k};
    if (art.hasSet()) {
        addSetTile(va, art, map, p, at, s);
        return;
    }
    const bool water = t.terrain == Terrain::Water;
    const int rank = Art::groundRank(t.terrain);
    if (water) addQuad(va, at, s, art.water(v, (static_cast<int>(time * 1.5f) + p.x * 3 + p.y) & 1));
    else addQuad(va, at, s, art.base(t.terrain, v));
    // The ground of the tiles around spills over the edges: weaker kinds first.
    std::array<Terrain, 8> around;  // the sides, then the corners NE, SE, SW, NW
    for (int k = 0; k < 8; ++k) {
        const P q = p + (k < 4 ? kDirs4[k] : kDirs8[2 * (k - 4) + 1]);
        around[static_cast<size_t>(k)] = map.inBounds(q) ? map.at(q).terrain : t.terrain;
    }
    // A corner only shows where neither side beside it is covered by the same kind of ground.
    const auto shows = [&](int k) {
        const int r = Art::groundRank(around[static_cast<size_t>(k)]);
        if (r <= rank) return false;
        return k < 4 || (Art::groundRank(around[static_cast<size_t>(k - 4)]) != r && Art::groundRank(around[static_cast<size_t>((k - 3) % 4)]) != r);
    };
    if (water)
        for (int k = 0; k < 8; ++k)
            if (shows(k)) addQuad(va, at, s, art.shore(k, v + k));
    for (int r = std::max(0, rank + 1); r <= 4; ++r)
        for (int k = 0; k < 8; ++k)
            if (Art::groundRank(around[static_cast<size_t>(k)]) == r && shows(k)) addQuad(va, at, s, art.fringe(around[static_cast<size_t>(k)], k, v + k));
    if (t.road) {
        addQuad(va, at, s, water ? art.bridge(map.roadMask(p)) : art.road(map.roadMask(p)));
        return;  // roads clear the trees and hills they run through
    }
    if (t.mine >= 0) return;
    if (t.city >= 0) return;
    const sf::IntRect f = art.feature(t.terrain, v);
    if (f.size.x > 0) addQuad(va, at, s, f);
}

}  // namespace im
