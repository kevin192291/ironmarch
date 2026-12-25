#include "world/MapGen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numeric>
#include <queue>

#include "core/Constants.hpp"
#include "world/Regions.hpp"

namespace im {

namespace {

const char* kPrefixes[] = {"Ash",  "Bel",  "Cor",  "Dun",  "Eld",   "Fen",   "Gar",  "Hal",  "Kel",  "Lor",  "Mar",
                           "Nor",  "Os",   "Pel",  "Quar", "Rav",   "Sol",   "Tor",  "Ulm",  "Vor",  "Wex",  "Yar",
                           "Zan",  "Bram", "Cal",  "Drak", "Ember", "Frost", "Glen", "Hart", "Iver", "Jun",  "Kest",
                           "Lynd", "Mor",  "Ner",  "Orr",  "Pyr",   "Rhun",  "Sten", "Tam",  "Vey",  "Wyr",  "Brin"};
const char* kSuffixes[] = {"ford", "holm",  "gate", "reach", "spire",  "wick", "haven", "stead",
                           "mark", "fall",  "crest", "moor", "burg",   "port", "dale",  "ridge",
                           "forge", "watch", "ton",  "mere", "hollow", "field", "rock", "bridge"};
const char* kKinds[] = {"New", "Old", "North", "South", "East", "West", "Upper", "Lower", "Great", "Little"};

template <size_t N>
const char* pick(const char* (&list)[N], Rng& rng) {
    return list[rng.range(0, static_cast<int>(N) - 1)];
}

float valueNoise(float x, float y, uint32_t seed) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    auto r = [&](int ix, int iy) { return static_cast<float>(hash2(ix, iy, seed) & 0xFFFFu) / 65535.0f; };
    const float sx = fx * fx * (3.f - 2.f * fx);
    const float sy = fy * fy * (3.f - 2.f * fy);
    const float a0 = r(x0, y0), b0 = r(x0, y0 + 1);
    const float a = a0 + (r(x0 + 1, y0) - a0) * sx;
    const float b = b0 + (r(x0 + 1, y0 + 1) - b0) * sx;
    return a + (b - a) * sy;
}

float fbm(float x, float y, uint32_t seed, int octaves) {
    float sum = 0.f, amp = 1.f, norm = 0.f, f = 1.f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoise(x * f, y * f, seed + static_cast<uint32_t>(i) * 101u);
        norm += amp;
        amp *= 0.5f;
        f *= 2.f;
    }
    return sum / norm;
}

float smoothstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// The value that `share` of the list lies below.
float quantile(std::vector<float> v, float share) {
    const auto at = v.begin() + static_cast<std::ptrdiff_t>(static_cast<float>(v.size() - 1) * share);
    std::nth_element(v.begin(), at, v.end());
    return *at;
}

// Labels 4-connected components of tiles matching `pred`; returns component sizes.
template <typename Pred>
std::vector<int> label(const Map& m, std::vector<int>& comp, Pred pred) {
    const Map::Tiles& tiles = m.tiles();
    const int n = m.size();
    comp.assign(static_cast<size_t>(n), -1);
    std::vector<int> sizes;
    std::vector<int> stack;
    for (int i = 0; i < n; ++i) {
        if (comp[static_cast<size_t>(i)] >= 0 || !pred(tiles[static_cast<size_t>(i)])) continue;
        const int id = static_cast<int>(sizes.size());
        sizes.push_back(0);
        stack.push_back(i);
        comp[static_cast<size_t>(i)] = id;
        while (!stack.empty()) {
            const int c = stack.back();
            stack.pop_back();
            sizes[static_cast<size_t>(id)]++;
            const P p = m.pos(c);
            for (P d : kDirs4) {
                const P q = p + d;
                if (!m.inBounds(q)) continue;
                const size_t qi = static_cast<size_t>(m.index(q));
                if (comp[qi] >= 0 || !pred(tiles[qi])) continue;
                comp[qi] = id;
                stack.push_back(static_cast<int>(qi));
            }
        }
    }
    return sizes;
}

// Lines where a noise field crosses its middle, 1 on the line and falling off beside it: ranges and belts.
float ridge(float n) { return 1.f - std::abs(2.f * n - 1.f); }

// What kind of country a map is.
enum class Country { Continent, Coast, Inland, Islands };

// Evens out ragged edges and single stray tiles: a tile with few of its own kind around it joins the majority.
void smooth(Map& map) {
    const std::shared_ptr<const Map::Tiles> before = map.snapshot();
    Map::Tiles& tiles = map.editTiles();  // (a copy: `before` still holds the old ones)
    for (int y = 0; y < map.h; ++y)
        for (int x = 0; x < map.w; ++x) {
            std::array<int, static_cast<size_t>(Terrain::Count)> count{};
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const P q{std::clamp(x + dx, 0, map.w - 1), std::clamp(y + dy, 0, map.h - 1)};
                    ++count[static_cast<size_t>((*before)[static_cast<size_t>(map.index(q))].terrain)];
                }
            Tile& t = tiles[static_cast<size_t>(y * map.w + x)];
            const auto most = std::max_element(count.begin(), count.end());
            if (count[static_cast<size_t>(t.terrain)] <= 4 && *most > count[static_cast<size_t>(t.terrain)])
                t.terrain = static_cast<Terrain>(most - count.begin());
        }
}

// Rivers run from inland to the nearest water, winding, and join on the way. They are cut as water
// tiles, one wide and two once a few have joined.
void cutRivers(Map& map, const std::vector<uint8_t>& mainland, int land, uint32_t s, Rng& rng) {
    const int wanted = land / 1100;
    if (wanted == 0) return;
    const size_t n = static_cast<size_t>(map.size());
    // From the water inwards: the way each tile drains.
    constexpr int kBuckets = 16;
    std::array<std::vector<int>, kBuckets> ring;
    std::vector<int> dist(n, 1 << 30), down(n, -1);
    size_t waiting = 0;
    for (size_t i = 0; i < n; ++i) {
        const P p = map.pos(static_cast<int>(i));
        const bool edge = p.x == 0 || p.y == 0 || p.x == map.w - 1 || p.y == map.h - 1;
        if (map.at(p).terrain != Terrain::Water && !edge) continue;
        dist[i] = 0;
        ring[0].push_back(static_cast<int>(i));
        ++waiting;
    }
    std::vector<int> now;
    for (int d = 0; waiting > 0; ++d) {
        now.clear();
        now.swap(ring[static_cast<size_t>(d % kBuckets)]);
        waiting -= now.size();
        for (int i : now) {
            if (dist[static_cast<size_t>(i)] != d) continue;
            for (P dir : kDirs4) {
                const P q = map.pos(i) + dir;
                if (!map.inBounds(q)) continue;
                const size_t qi = static_cast<size_t>(map.index(q));
                if (d + 1 >= dist[qi]) continue;
                // Soft and hard ground in patches a few tiles wide, so rivers wind between them.
                const float hard = std::clamp((valueNoise(static_cast<float>(q.x) / 4.5f, static_cast<float>(q.y) / 4.5f, s) - 0.25f) * 2.f, 0.f, 1.f);
                const int step = 1 + static_cast<int>(12.f * hard) + static_cast<int>(hash2(q.x, q.y, s) % 3u);
                if (d + step >= dist[qi]) continue;
                dist[qi] = d + step;
                down[qi] = i;
                ring[static_cast<size_t>((d + step) % kBuckets)].push_back(static_cast<int>(qi));
                ++waiting;
            }
        }
    }
    std::vector<int> flow(n, 0);
    for (int k = 0; k < wanted; ++k) {
        int source = -1;
        for (int tries = 0; tries < 8; ++tries) {  // the farthest inland of a few places
            const int i = rng.range(0, static_cast<int>(n) - 1);
            if (!mainland[static_cast<size_t>(i)] || flow[static_cast<size_t>(i)] > 0) continue;
            if (source < 0 || dist[static_cast<size_t>(i)] > dist[static_cast<size_t>(source)]) source = i;
        }
        if (source < 0 || dist[static_cast<size_t>(source)] < 60) continue;
        for (int i = source; i >= 0; i = down[static_cast<size_t>(i)]) ++flow[static_cast<size_t>(i)];
    }
    Map::Tiles& tiles = map.editTiles();
    for (size_t i = 0; i < n; ++i) {
        if (flow[i] == 0) continue;
        tiles[i].terrain = Terrain::Water;
        if (flow[i] < 3) continue;
        const P p = map.pos(static_cast<int>(i));
        for (P side : {P{1, 0}, P{0, 1}})
            if (map.inBounds(p + side)) tiles[static_cast<size_t>(map.index(p + side))].terrain = Terrain::Water;
    }
}

// Land, sea and what grows on it: broad regions with smooth edges, not a speckle. Returns the size of
// the largest landmass (0 = nothing usable) and marks its tiles in `mainland`.
int shapeLand(Map& map, uint32_t s, Rng& rng, std::vector<uint8_t>& mainland) {
    const int w = map.w, h = map.h, n = map.size();
    const float wide = static_cast<float>(std::max(w, h));
    const Country country = n < 48 * 48 ? Country::Continent : static_cast<Country>(rng.range(0, 3));
    const auto between = [&](double a, double b) { return static_cast<float>(a + (b - a) * rng.unit()); };
    float seaShare = 0.36f, rim = 0.5f;
    P tilt{0, 0};
    switch (country) {
        case Country::Coast:
            seaShare = between(0.18, 0.30);
            rim = 0.f;
            tilt = kDirs8[rng.range(0, 7)];
            break;
        case Country::Inland:
            seaShare = between(0.05, 0.13);
            rim = 0.f;
            break;
        case Country::Islands:
            seaShare = between(0.40, 0.48);
            rim = 0.25f;
            break;
        default: seaShare = between(0.28, 0.40); break;
    }
    const float coldShare = between(0.0, 0.22), dryShare = between(0.03, 0.24);
    const float northCold = rng.chance(0.5) ? 1.f : -1.f;

    // The size of a region: a third of a small map, and never more than some 130 tiles, so that a big
    // map has more of them and not larger ones. Big maps have continents and seas on top.
    const float span = std::clamp(wide * 0.30f, 12.f, 130.f);
    const float huge = std::clamp((wide - 300.f) / 600.f, 0.f, 1.f) * 0.8f;
    const size_t count = static_cast<size_t>(n);
    std::vector<float> elev(count), relief(count), trees(count), moist(count), warmth(count);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            const size_t i = static_cast<size_t>(y * w + x);
            // Bending the grid the noise is read from gives bays, capes and curved ranges.
            const float bx = fx + (fbm(fx / span * 1.7f, fy / span * 1.7f, s ^ 0x11u, 2) - 0.5f) * span * 0.9f;
            const float by = fy + (fbm(fx / span * 1.7f + 40.f, fy / span * 1.7f, s ^ 0x22u, 2) - 0.5f) * span * 0.9f;
            const float dx = (fx + 0.5f) / static_cast<float>(w) * 2.f - 1.f;
            const float dy = (fy + 0.5f) / static_cast<float>(h) * 2.f - 1.f;
            const float r = 0.5f * std::max(std::abs(dx), std::abs(dy)) + 0.5f * std::sqrt(dx * dx + dy * dy) / 1.4142f;
            elev[i] = fbm(bx / span, by / span, s, 4) - smoothstep(0.55f, 1.0f, r) * rim + 0.28f * (dx * static_cast<float>(tilt.x) + dy * static_cast<float>(tilt.y));
            if (huge > 0.f) elev[i] += huge * (fbm(fx / wide * 4.f + 31.f, fy / wide * 4.f + 17.f, s ^ 0x51EDu, 2) - 0.5f);
            const float range = ridge(fbm(bx / span * 1.3f + 7.f, by / span * 1.3f, s ^ 0xBEEFu, 2));
            relief[i] = range * range + 0.65f * fbm(fx / span * 0.9f, fy / span * 0.9f + 9.f, s ^ 0x77u, 2);
            moist[i] = fbm(fx / span + 100.f, fy / span, s ^ 0xA5A5u, 2);
            trees[i] = 0.45f * ridge(fbm(bx / span * 2.2f, by / span * 2.2f + 60.f, s ^ 0xF0F0u, 2)) + 0.7f * moist[i];
            warmth[i] = northCold * dy * 0.35f + fbm(bx / span * 0.7f, by / span * 0.7f + 50.f, s ^ 0xC0A5u, 2);
        }
    const float sea = quantile(elev, seaShare);
    const auto onLand = [&](const std::vector<float>& v, float share) {
        std::vector<float> l;
        l.reserve(v.size());
        for (size_t i = 0; i < v.size(); ++i)
            if (elev[i] >= sea) l.push_back(v[i]);
        return l.empty() ? 0.f : quantile(std::move(l), share);
    };
    const float mountain = onLand(relief, 0.94f), hill = onLand(relief, 0.85f);
    const float forest = onLand(trees, 0.72f), low = onLand(elev, 0.30f), wet = onLand(moist, 0.80f);
    const float cold = onLand(warmth, coldShare), dry = onLand(warmth, 1.f - dryShare);
    Map::Tiles& tiles = map.editTiles();
    for (size_t i = 0; i < count; ++i) {
        Terrain& t = tiles[i].terrain;
        if (elev[i] < sea) t = Terrain::Water;
        else if (relief[i] >= mountain) t = Terrain::Mountains;
        else if (warmth[i] < cold) t = Terrain::Snow;
        else if (relief[i] >= hill) t = Terrain::Hills;
        else if (warmth[i] > dry) t = Terrain::Desert;
        else if (moist[i] > wet && elev[i] < low) t = Terrain::Swamp;
        else if (trees[i] > forest) t = Terrain::Forest;
        else t = Terrain::Plains;
    }
    smooth(map);
    smooth(map);

    // Groves and knolls scattered over the open country.
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            Tile& t = map.editTiles()[static_cast<size_t>(y * w + x)];
            if (t.terrain != Terrain::Plains && t.terrain != Terrain::Desert && t.terrain != Terrain::Snow) continue;
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (t.terrain == Terrain::Plains && fbm(fx / 4.f, fy / 4.f + 20.f, s ^ 0x9E9Eu, 2) > 0.71f) t.terrain = Terrain::Forest;
            else if (fbm(fx / 3.5f + 80.f, fy / 3.5f, s ^ 0x4B4Bu, 2) > 0.78f) t.terrain = Terrain::Hills;
        }

    // Fill ponds and sink specks of land. The largest landmass is the one everybody lives on.
    Map::Tiles& t2 = map.editTiles();
    std::vector<int> comp;
    const std::vector<int> waters = label(map, comp, [](const Tile& t) { return t.terrain == Terrain::Water; });
    for (size_t i = 0; i < count; ++i)
        if (comp[i] >= 0 && waters[static_cast<size_t>(comp[i])] <= 8) t2[i].terrain = Terrain::Plains;
    const std::vector<int> lands = label(map, comp, [](const Tile& t) { return t.terrain != Terrain::Water; });
    if (lands.empty()) return 0;
    const auto largest = std::max_element(lands.begin(), lands.end());
    const int keep = static_cast<int>(largest - lands.begin());
    mainland.assign(count, 0);
    for (size_t i = 0; i < count; ++i) {
        if (comp[i] < 0) continue;
        if (comp[i] == keep) mainland[i] = 1;
        else if (lands[static_cast<size_t>(comp[i])] < 14) t2[i].terrain = Terrain::Water;
    }

    // Beaches along the sea, one or two tiles deep, with gaps. (Rivers come later: they have green banks.)
    std::vector<uint8_t> beach(count, 0);
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            const Terrain here = map.at({x, y}).terrain;
            if (here == Terrain::Water || here == Terrain::Mountains || here == Terrain::Snow) continue;
            const float sand = fbm(static_cast<float>(x) / 11.f, static_cast<float>(y) / 11.f + 70.f, s ^ 0x5A5Au, 2);
            if (sand < 0.42f) continue;
            const int depth = sand > 0.55f ? 2 : 1;
            for (int dy = -depth; dy <= depth; ++dy)
                for (int dx = -depth; dx <= depth; ++dx) {
                    const P q{x + dx, y + dy};
                    if (map.inBounds(q) && map.at(q).terrain == Terrain::Water) beach[static_cast<size_t>(y * w + x)] = 1;
                }
        }
    for (size_t i = 0; i < count; ++i)
        if (beach[i]) t2[i].terrain = Terrain::Desert;

    cutRivers(map, mainland, *largest, s ^ 0x3333u, rng);

    // Woods, sand, snow and rock come in patches at least two tiles wide.
    const auto kind = [&](P p, Terrain own) { return map.inBounds(p) ? map.at(p).terrain : own; };
    for (int pass = 0; pass < 6; ++pass) {
        bool changed = false;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const P p{x, y};
                const Terrain own = map.at(p).terrain;
                if (own != Terrain::Forest && own != Terrain::Desert && own != Terrain::Snow && own != Terrain::Mountains) continue;
                const auto alone = [&](P d) { return kind(p + d, own) != own && kind(p - d, own) != own; };
                if (!alone({1, 0}) && !alone({0, 1})) continue;
                map.edit(p).terrain = Terrain::Plains;
                changed = true;
            }
        if (!changed) break;
    }
    return *largest;
}

}  // namespace

std::string CityNames::next(Rng& rng) {
    for (int tries = 0;; ++tries) {
        std::string n = std::string(pick(kPrefixes, rng)) + pick(kSuffixes, rng);
        if (tries >= 8) n = std::string(pick(kKinds, rng)) + " " + n;  // most plain names are gone
        if (tries >= 40) n += " " + std::to_string(used_.size() + 1);
        if (used_.insert(n).second) return n;
    }
}

int roadCost(const Map& map, P p) {
    const Tile& t = map.at(p);
    if (t.road) return 1;
    if (t.city >= 0) return 2;
    if (t.mine >= 0) return 0;
    switch (t.terrain) {
        case Terrain::Water: {
            // A bridge, where land is near on both sides.
            for (P d : {P{1, 0}, P{0, 1}}) {
                int a = 1, b = 1;
                while (a <= 3 && map.inBounds(p + d * a) && !map.isLand(p + d * a)) ++a;
                while (b <= 3 && map.inBounds(p - d * b) && !map.isLand(p - d * b)) ++b;
                if (a + b <= 4 && map.isLand(p + d * a) && map.isLand(p - d * b)) return 13;
            }
            return 0;
        }
        case Terrain::Mountains: return 0;
        case Terrain::Forest: return 6;
        case Terrain::Hills:
        case Terrain::Swamp: return 8;
        case Terrain::Desert:
        case Terrain::Snow: return 5;
        default: return 4;
    }
}

void layRoad(Map& map, P p) {
    Tile& t = map.edit(p);
    if (t.city >= 0) return;
    t.road = true;
    if (t.terrain == Terrain::Forest || t.terrain == Terrain::Hills || t.terrain == Terrain::Swamp) t.terrain = Terrain::Plains;
}

void placeMines(MapData& m, Rng& rng) {
    Map& map = m.map;
    if (m.cities.empty()) return;
    // Where the cities can be reached from, on wheels and on foot.
    std::vector<uint8_t> reached(static_cast<size_t>(map.size()), 0);
    for (const auto& [mc, bit] : {std::pair{MC_Wheels, 1}, std::pair{MC_Foot, 2}}) {
        std::vector<P> todo;
        for (const CitySite& c : m.cities) todo.push_back(c.pos);
        while (!todo.empty()) {
            const P p = todo.back();
            todo.pop_back();
            for (P d : kDirs4) {
                const P q = p + d;
                if (map.moveCost(q, mc) >= kImpassable) continue;
                uint8_t& r = reached[static_cast<size_t>(map.index(q))];
                if (r & bit) continue;
                r = static_cast<uint8_t>(r | bit);
                todo.push_back(q);
            }
        }
    }
    const auto near = [&](P p, int r, auto pred) {
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx)
                if (map.inBounds(p + P{dx, dy}) && pred(map.at(p + P{dx, dy}))) return true;
        return false;
    };
    const int wanted = std::max(3, static_cast<int>(m.cities.size()) * 6 / 10);
    for (int tries = wanted * 300; tries > 0 && static_cast<int>(m.mines.size()) < wanted; --tries) {
        const P p{rng.range(1, map.w - 2), rng.range(1, map.h - 2)};
        const Tile& t = map.at(p);
        if ((t.terrain != Terrain::Hills && t.terrain != Terrain::Forest) || t.road || t.city >= 0) continue;
        const uint8_t r = reached[static_cast<size_t>(map.index(p))];
        if (r == 2) continue;  // people on foot get there, but no Bulldozer
        if (near(p, 1, [](const Tile& o) { return o.city >= 0; }) || near(p, 2, [](const Tile& o) { return o.mine >= 0; })) continue;
        MineKind kind = MineKind::Wood;
        if (t.terrain == Terrain::Hills) kind = near(p, 2, [](const Tile& o) { return o.terrain == Terrain::Mountains; }) && rng.chance(0.6) ? MineKind::Gold : MineKind::Coal;
        else if (rng.chance(0.5)) continue;  // there is much more forest than hills
        map.edit(p).mine = static_cast<int32_t>(m.mines.size());
        m.mines.push_back({p, kind});
    }
}

bool roadToNetwork(const Map& map, P from, std::vector<P>& path) {
    constexpr int kReach = 80;
    constexpr int kSide = 2 * kReach + 1;
    const P corner = from - P{kReach, kReach};
    std::vector<int> dist(static_cast<size_t>(kSide * kSide), 1 << 30), parent(dist.size(), -1);
    using Node = std::pair<int, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    const int start = kReach * kSide + kReach;
    dist[static_cast<size_t>(start)] = 0;
    open.push({0, start});
    path.clear();
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != dist[static_cast<size_t>(i)]) continue;
        const P local{i % kSide, i / kSide};
        const Tile& here = map.at(corner + local);
        if (i != start && (here.road || here.city >= 0)) {
            for (int k = i; k != start; k = parent[static_cast<size_t>(k)]) path.push_back(corner + P{k % kSide, k / kSide});
            return true;
        }
        for (P dir : kDirs4) {
            const P q = local + dir;
            if (q.x < 0 || q.y < 0 || q.x >= kSide || q.y >= kSide || !map.inBounds(corner + q)) continue;
            const int step = roadCost(map, corner + q);
            const size_t qi = static_cast<size_t>(q.y * kSide + q.x);
            if (step <= 0 || d + step >= dist[qi]) continue;
            dist[qi] = d + step;
            parent[qi] = i;
            open.push({d + step, static_cast<int>(qi)});
        }
    }
    return false;
}

bool generateMap(MapData& out, int w, int h, uint64_t seed) {
    Rng rng(seed * 7919u + 17u);
    for (int attempt = 0; attempt < 80; ++attempt) {
        Map& map = out.map;
        map.resize(w, h);
        const int n = map.size();
        std::vector<uint8_t> mainland;
        const int land = shapeLand(map, static_cast<uint32_t>(rng.next()), rng, mainland);
        if (land < n * 25 / 100) continue;

        // City sites: open land, not on the coast edge of the map.
        std::vector<P> open;
        for (int i = 0; i < n; ++i) {
            const P p = map.pos(i);
            const Terrain t = map.at(p).terrain;
            if (!mainland[static_cast<size_t>(i)] || t == Terrain::Water || t == Terrain::Mountains || t == Terrain::Swamp || p.x < 2 || p.y < 2 || p.x > w - 3 || p.y > h - 3) continue;
            open.push_back(p);
        }
        if (open.size() < 20) continue;
        // A city for every 27 tiles of land or so, thicker on some maps than on others. (Maps far bigger than
        // the random ones get fewer, or there would be tens of thousands.)
        const double perCity = 27.0 * (0.75 + 0.6 * rng.unit()) * std::pow(std::max(1.0, n / 65000.0), 0.6);
        const int wanted = std::max(8, static_cast<int>(land / perCity));
        std::vector<P> sites;
        std::vector<uint8_t> taken(static_cast<size_t>(n), 0);
        for (int k = 0; k < wanted * 40 && static_cast<int>(sites.size()) < wanted; ++k) {
            const P p = open[static_cast<size_t>(rng.range(0, static_cast<int>(open.size()) - 1))];
            // Some stand two tiles from the next, most three to five: scattered, not in a pattern.
            const int gap = rng.chance(0.15) ? 1 : rng.chance(0.45) ? 2 : 3;
            bool room = true;
            for (int dy = -gap; dy <= gap && room; ++dy)
                for (int dx = std::abs(dy) - gap; dx <= gap - std::abs(dy) && room; ++dx) {
                    const P q = p + P{dx, dy};
                    room = !map.inBounds(q) || !taken[static_cast<size_t>(map.index(q))];
                }
            if (!room) continue;
            taken[static_cast<size_t>(map.index(p))] = 1;
            sites.push_back(p);
        }
        // Roads join the towns; most villages lie off them, in open country.
        const size_t towns = std::min(sites.size(), std::max<size_t>(8, sites.size() * 22 / 100));
        const std::vector<P> villages(sites.begin() + static_cast<std::ptrdiff_t>(towns), sites.end());
        sites.resize(towns);

        // Roads: the cheapest network that joins all the towns, plus some extra links between near neighbours.
        const Regions regions = growRegions(map, sites, [&](int i) { return roadCost(map, map.pos(i)); });
        std::vector<Regions::Border> links = regions.borders;
        std::sort(links.begin(), links.end(), [](const auto& x, const auto& y) {
            return x.cost != y.cost ? x.cost < y.cost : (x.a != y.a ? x.a < y.a : x.b < y.b);
        });
        std::vector<int> group(sites.size());
        std::iota(group.begin(), group.end(), 0);
        auto find = [&](int x) {
            while (group[static_cast<size_t>(x)] != x) x = group[static_cast<size_t>(x)] = group[static_cast<size_t>(group[static_cast<size_t>(x)])];
            return x;
        };
        const double shortLink = std::sqrt(perCity * 4.5) * 7.0;
        std::vector<Regions::Border> build;
        for (const Regions::Border& l : links) {
            const int a = find(l.a), b = find(l.b);
            if (a == b && !(l.cost <= shortLink && rng.chance(0.25))) continue;
            build.push_back(l);
            group[static_cast<size_t>(a)] = b;
        }
        // Mountains can cut a corner of the land off from the roads: no city is founded there.
        std::vector<int> members(sites.size(), 0);
        for (size_t i = 0; i < sites.size(); ++i) ++members[static_cast<size_t>(find(static_cast<int>(i)))];
        const int hub = static_cast<int>(std::max_element(members.begin(), members.end()) - members.begin());
        if (members[static_cast<size_t>(hub)] < std::max(6, static_cast<int>(towns) / 2)) continue;

        CityNames names;
        out.name = names.next(rng);
        out.cities.clear();
        const auto settle = [&](P p, int size) {
            Tile& t = map.edit(p);
            if (t.terrain != Terrain::Desert && t.terrain != Terrain::Snow) t.terrain = Terrain::Plains;
            t.road = false;
            t.city = static_cast<int32_t>(out.cities.size());
            out.cities.push_back({p, size, names.next(rng)});
        };
        for (size_t i = 0; i < sites.size(); ++i) {
            if (find(static_cast<int>(i)) != hub) continue;
            const double r = rng.unit();
            settle(sites[i], r < 0.3 ? 1 : (r < 0.7 ? 2 : 3));
        }
        for (const Regions::Border& l : build) {
            if (find(l.a) != hub) continue;
            for (int end : {l.tileA, l.tileB})
                for (int i = end; i >= 0; i = regions.parent[static_cast<size_t>(i)]) layRoad(map, map.pos(i));
        }
        // Villages that no wheels can reach get a road; where none can be built, there is no village.
        std::vector<uint8_t> reached(static_cast<size_t>(n), 0);
        const auto spread = [&](P from) {
            std::vector<P> todo{from};
            while (!todo.empty()) {
                const P p = todo.back();
                todo.pop_back();
                for (P d : kDirs4) {
                    const P q = p + d;
                    if (map.moveCost(q, MC_Wheels) >= kImpassable || reached[static_cast<size_t>(map.index(q))]) continue;
                    reached[static_cast<size_t>(map.index(q))] = 1;
                    todo.push_back(q);
                }
            }
        };
        spread(sites[static_cast<size_t>(hub)]);
        for (P p : villages) {
            if (!reached[static_cast<size_t>(map.index(p))]) {
                std::vector<P> road;
                if (!roadToNetwork(map, p, road)) continue;
                for (P r : road) layRoad(map, r);
                spread(p);
            }
            settle(p, rng.chance(0.85) ? 1 : 2);
        }
        out.mines.clear();
        placeMines(out, rng);
        return true;
    }
    return false;
}

const MapSizeInfo& mapSizeInfo(MapSize s) {
    static constexpr MapSizeInfo kInfo[] = {{"Any", 48, 252}, {"Small", 48, 99}, {"Medium", 100, 159}, {"Large", 160, 252}};
    return kInfo[static_cast<int>(s)];
}

P randomMapSize(MapSize s, Rng& rng) {
    // Width, height and how often: a spread of sizes that is known to play well.
    static constexpr int kSizes[][3] = {
        {48, 48, 25}, {52, 52, 4}, {60, 60, 7}, {68, 68, 3}, {68, 72, 1}, {72, 72, 1}, {80, 80, 4},
        {76, 92, 1}, {96, 96, 1}, {48, 100, 1}, {100, 100, 101}, {108, 108, 1}, {112, 112, 2}, {64, 116, 1},
        {120, 120, 8}, {124, 124, 4}, {48, 128, 1}, {128, 100, 1}, {128, 128, 4}, {136, 136, 2}, {140, 48, 1},
        {140, 140, 6}, {144, 144, 2}, {80, 148, 1}, {100, 148, 1}, {148, 100, 2}, {148, 148, 16}, {148, 152, 1},
        {152, 152, 2}, {160, 100, 1}, {160, 160, 4}, {124, 172, 1}, {172, 172, 1}, {176, 176, 2}, {180, 180, 3},
        {188, 188, 1}, {72, 200, 1}, {100, 200, 1}, {200, 148, 2}, {200, 150, 3}, {200, 168, 1}, {200, 200, 18},
        {220, 220, 7}, {240, 240, 1}, {248, 148, 1}, {248, 248, 9}, {48, 252, 1}, {252, 48, 1}, {72, 252, 1},
        {148, 252, 1}, {252, 252, 36},
    };
    const MapSizeInfo& range = mapSizeInfo(s);
    const auto fits = [&](const int* z) { return std::max(z[0], z[1]) >= range.lo && std::max(z[0], z[1]) <= range.hi; };
    int total = 0;
    for (const auto& z : kSizes) total += fits(z) ? z[2] : 0;
    int pick = rng.range(0, total - 1);
    for (const auto& z : kSizes)
        if (fits(z) && (pick -= z[2]) < 0) return {z[0], z[1]};
    return {100, 100};
}

}  // namespace im
