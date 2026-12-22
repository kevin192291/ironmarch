#include "world/Map.hpp"

#include <cmath>
#include <queue>

namespace im {

void Map::resize(int width, int height) {
    w = width;
    h = height;
    tiles.assign(static_cast<size_t>(w) * static_cast<size_t>(h), Tile{});
}

int Map::moveCost(P p, MoveClass mc) const {
    if (!inBounds(p)) return kImpassable;
    const Tile& t = at(p);
    if (t.terrain == Terrain::Water) return kImpassable;
    if (t.road || t.city >= 0) return 1;
    return terrainInfo(t.terrain).moveCost[mc];
}

int Map::roadMask(P p) const {
    int m = 0;
    for (int d = 0; d < 4; ++d) {
        const P q = p + kDirs4[d];
        if (inBounds(q) && (at(q).road || at(q).city >= 0)) m |= 1 << d;
    }
    return m;
}

namespace {

float valueNoise(float x, float y, uint32_t seed) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    auto r = [&](int ix, int iy) { return static_cast<float>(hash2(ix, iy, seed) & 0xFFFFu) / 65535.0f; };
    const float sx = fx * fx * (3.f - 2.f * fx);
    const float sy = fy * fy * (3.f - 2.f * fy);
    const float a = r(x0, y0) + (r(x0 + 1, y0) - r(x0, y0)) * sx;
    const float b = r(x0, y0 + 1) + (r(x0 + 1, y0 + 1) - r(x0, y0 + 1)) * sx;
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

// Labels 4-connected components of tiles matching `pred`; returns component sizes.
template <typename Pred>
std::vector<int> label(const Map& m, std::vector<int>& comp, Pred pred) {
    const int n = m.w * m.h;
    comp.assign(static_cast<size_t>(n), -1);
    std::vector<int> sizes;
    std::vector<int> stack;
    for (int i = 0; i < n; ++i) {
        if (comp[static_cast<size_t>(i)] >= 0 || !pred(m.tiles[static_cast<size_t>(i)])) continue;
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
                if (comp[qi] >= 0 || !pred(m.tiles[qi])) continue;
                comp[qi] = id;
                stack.push_back(static_cast<int>(qi));
            }
        }
    }
    return sizes;
}

// Cheapest 4-connected route for a road between two tiles. Avoids water and mountains,
// prefers open ground and existing roads. Empty if there is no route.
std::vector<P> roadRoute(const Map& m, P from, P to) {
    const int n = m.w * m.h;
    std::vector<int> dist(static_cast<size_t>(n), 1 << 30);
    std::vector<int> parent(static_cast<size_t>(n), -1);
    using Node = std::pair<int, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    const int s = m.index(from);
    dist[static_cast<size_t>(s)] = 0;
    open.push({0, s});
    const int goal = m.index(to);
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d != dist[static_cast<size_t>(i)]) continue;
        if (i == goal) break;
        const P p = m.pos(i);
        for (P dir : kDirs4) {
            const P q = p + dir;
            if (!m.inBounds(q)) continue;
            const Tile& t = m.at(q);
            if (t.terrain == Terrain::Water || t.terrain == Terrain::Mountains) continue;
            int c = 4;
            if (t.road) c = 1;
            else if (t.city >= 0) c = 2;
            else if (t.terrain == Terrain::Forest) c = 6;
            else if (t.terrain == Terrain::Hills) c = 8;
            else if (t.terrain == Terrain::Desert) c = 5;
            const size_t qi = static_cast<size_t>(m.index(q));
            if (d + c < dist[qi]) {
                dist[qi] = d + c;
                parent[qi] = i;
                open.push({d + c, static_cast<int>(qi)});
            }
        }
    }
    std::vector<P> path;
    if (parent[static_cast<size_t>(goal)] < 0 && goal != s) return path;
    for (int i = goal; i >= 0; i = parent[static_cast<size_t>(i)]) path.push_back(m.pos(i));
    std::reverse(path.begin(), path.end());
    return path;
}

}  // namespace

MapGenResult generateMap(Map& map, int w, int h, int players, uint64_t seed) {
    Rng rng(seed * 7919u + 17u);
    MapGenResult out;
    for (int attempt = 0; attempt < 80; ++attempt) {
        const uint32_t s = static_cast<uint32_t>(rng.next());
        map.resize(w, h);
        const int n = w * h;
        std::vector<float> elev(static_cast<size_t>(n)), moist(static_cast<size_t>(n));
        const float scale = 1.0f / 8.0f;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                float e = fbm(static_cast<float>(x) * scale, static_cast<float>(y) * scale, s, 4);
                const float dx = (static_cast<float>(x) + 0.5f) / static_cast<float>(w) * 2.f - 1.f;
                const float dy = (static_cast<float>(y) + 0.5f) / static_cast<float>(h) * 2.f - 1.f;
                const float r = 0.5f * std::max(std::abs(dx), std::abs(dy)) + 0.5f * std::sqrt(dx * dx + dy * dy) / 1.4142f;
                e -= smoothstep(0.55f, 1.0f, r) * 0.5f;
                elev[static_cast<size_t>(y * w + x)] = e;
                moist[static_cast<size_t>(y * w + x)] =
                    fbm(static_cast<float>(x) * scale * 1.3f + 100.f, static_cast<float>(y) * scale * 1.3f, s ^ 0xA5A5A5u, 3);
            }

        std::vector<float> sorted = elev;
        std::sort(sorted.begin(), sorted.end());
        const float seaLevel = sorted[static_cast<size_t>(static_cast<float>(n) * 0.40f)];
        const float mountainLevel = sorted[static_cast<size_t>(static_cast<float>(n) * 0.955f)];
        const float hillLevel = sorted[static_cast<size_t>(static_cast<float>(n) * 0.88f)];

        std::vector<float> landMoist;
        for (int i = 0; i < n; ++i)
            if (elev[static_cast<size_t>(i)] >= seaLevel) landMoist.push_back(moist[static_cast<size_t>(i)]);
        if (landMoist.empty()) continue;
        std::sort(landMoist.begin(), landMoist.end());
        const float desertT = landMoist[landMoist.size() * 12 / 100];
        const float forestT = landMoist[landMoist.size() * 70 / 100];

        for (int i = 0; i < n; ++i) {
            Tile& t = map.tiles[static_cast<size_t>(i)];
            const float e = elev[static_cast<size_t>(i)];
            const float mo = moist[static_cast<size_t>(i)];
            if (e < seaLevel) t.terrain = Terrain::Water;
            else if (e >= mountainLevel) t.terrain = Terrain::Mountains;
            else if (e >= hillLevel) t.terrain = Terrain::Hills;
            else if (mo < desertT) t.terrain = Terrain::Desert;
            else if (mo > forestT) t.terrain = Terrain::Forest;
            else t.terrain = Terrain::Plains;
        }
        for (int x = 0; x < w; ++x) {
            map.at({x, 0}).terrain = Terrain::Water;
            map.at({x, h - 1}).terrain = Terrain::Water;
        }
        for (int y = 0; y < h; ++y) {
            map.at({0, y}).terrain = Terrain::Water;
            map.at({w - 1, y}).terrain = Terrain::Water;
        }

        // Fill small lakes; keep only the largest landmass so every city can be reached.
        std::vector<int> comp;
        {
            auto sizes = label(map, comp, [](const Tile& t) { return t.terrain == Terrain::Water; });
            std::vector<bool> edge(sizes.size(), false);
            for (int i = 0; i < n; ++i) {
                const P p = map.pos(i);
                const int c = comp[static_cast<size_t>(i)];
                if (c >= 0 && (p.x == 0 || p.y == 0 || p.x == w - 1 || p.y == h - 1)) edge[static_cast<size_t>(c)] = true;
            }
            for (int i = 0; i < n; ++i) {
                const int c = comp[static_cast<size_t>(i)];
                if (c >= 0 && !edge[static_cast<size_t>(c)] && sizes[static_cast<size_t>(c)] <= 6)
                    map.tiles[static_cast<size_t>(i)].terrain = Terrain::Plains;
            }
        }
        auto sizes = label(map, comp, [](const Tile& t) { return t.terrain != Terrain::Water; });
        int largest = -1;
        for (int i = 0; i < static_cast<int>(sizes.size()); ++i)
            if (largest < 0 || sizes[static_cast<size_t>(i)] > sizes[static_cast<size_t>(largest)]) largest = i;
        if (largest < 0) continue;
        const int landSize = sizes[static_cast<size_t>(largest)];
        if (landSize < std::max(players * 60, n * 40 / 100)) continue;
        for (int i = 0; i < n; ++i)
            if (comp[static_cast<size_t>(i)] >= 0 && comp[static_cast<size_t>(i)] != largest)
                map.tiles[static_cast<size_t>(i)].terrain = Terrain::Water;

        // City sites: open land, not on the coast edge of the map.
        std::vector<P> cand;
        for (int i = 0; i < n; ++i) {
            const P p = map.pos(i);
            const Terrain t = map.tiles[static_cast<size_t>(i)].terrain;
            if (t == Terrain::Water || t == Terrain::Mountains) continue;
            if (p.x < 2 || p.y < 2 || p.x > w - 3 || p.y > h - 3) continue;
            cand.push_back(p);
        }
        if (static_cast<int>(cand.size()) < players * 10) continue;

        // Capitals: spread out by farthest-point sampling, starting far from the centre of the land.
        P centroid{0, 0};
        for (P p : cand) centroid = centroid + p;
        centroid = {centroid.x / static_cast<int>(cand.size()), centroid.y / static_cast<int>(cand.size())};
        std::vector<CitySite> sites;
        {
            P first = cand[0];
            int best = -1;
            for (P p : cand) {
                const int d = manhattan(p, centroid) * 16 + rng.range(0, 15);
                if (d > best) {
                    best = d;
                    first = p;
                }
            }
            sites.push_back({first, 4, 0});
        }
        for (int k = 1; k < players; ++k) {
            P pick = cand[0];
            int best = -1;
            for (P p : cand) {
                int md = 1 << 30;
                for (const CitySite& c : sites) md = std::min(md, manhattan(p, c.pos));
                // Keep capitals off the very edge of the land so they have room around them.
                int land = 0;
                for (int dy = -2; dy <= 2; ++dy)
                    for (int dx = -2; dx <= 2; ++dx)
                        if (map.isLand({p.x + dx, p.y + dy})) ++land;
                const int score = md * 4 + land / 3;
                if (score > best) {
                    best = score;
                    pick = p;
                }
            }
            sites.push_back({pick, 4, k});
        }
        int minCapDist = 1 << 30;
        for (size_t a = 0; a < sites.size(); ++a)
            for (size_t b = a + 1; b < sites.size(); ++b) minCapDist = std::min(minCapDist, manhattan(sites[a].pos, sites[b].pos));
        if (players > 1 && minCapDist < (w + h) / 4) continue;

        // Neutral cities: best-candidate sampling keeps them evenly spread.
        const int wanted = std::max(players * 4, landSize / 19);
        for (int k = 0; k < wanted * 3 && static_cast<int>(sites.size()) < wanted + players; ++k) {
            P pick = kNoPos;
            int best = -1;
            for (int tries = 0; tries < 24; ++tries) {
                const P p = cand[static_cast<size_t>(rng.range(0, static_cast<int>(cand.size()) - 1))];
                int md = 1 << 30;
                for (const CitySite& c : sites) md = std::min(md, manhattan(p, c.pos));
                if (md < 4) continue;
                if (md > best) {
                    best = md;
                    pick = p;
                }
            }
            if (pick == kNoPos) continue;
            const double r = rng.unit();
            sites.push_back({pick, r < 0.45 ? 1 : (r < 0.82 ? 2 : 3), -1});
        }
        if (static_cast<int>(sites.size()) < players * 4) continue;

        for (size_t i = 0; i < sites.size(); ++i) {
            Tile& t = map.at(sites[i].pos);
            if (t.terrain != Terrain::Desert) t.terrain = Terrain::Plains;
            t.city = static_cast<int16_t>(i);
        }

        // Roads: a minimum spanning tree over the cities plus some short extra links.
        struct Edge {
            int d, a, b;
        };
        std::vector<Edge> edges;
        for (int a = 0; a < static_cast<int>(sites.size()); ++a)
            for (int b = a + 1; b < static_cast<int>(sites.size()); ++b)
                edges.push_back({manhattan(sites[static_cast<size_t>(a)].pos, sites[static_cast<size_t>(b)].pos), a, b});
        std::sort(edges.begin(), edges.end(), [](const Edge& x, const Edge& y) { return x.d < y.d; });
        std::vector<int> uf(sites.size());
        for (size_t i = 0; i < uf.size(); ++i) uf[i] = static_cast<int>(i);
        auto find = [&](int x) {
            while (uf[static_cast<size_t>(x)] != x) x = uf[static_cast<size_t>(x)] = uf[static_cast<size_t>(uf[static_cast<size_t>(x)])];
            return x;
        };
        bool roadsOk = true;
        int joined = 0;
        auto lay = [&](int a, int b) {
            const auto path = roadRoute(map, sites[static_cast<size_t>(a)].pos, sites[static_cast<size_t>(b)].pos);
            if (path.empty()) return false;
            for (P p : path) {
                Tile& t = map.at(p);
                if (t.city >= 0) continue;
                t.road = true;
                if (t.terrain == Terrain::Forest || t.terrain == Terrain::Hills) t.terrain = Terrain::Plains;
            }
            return true;
        };
        for (const Edge& e : edges) {
            const int ra = find(e.a), rb = find(e.b);
            if (ra == rb) {
                if (e.d <= 7 && rng.chance(0.25)) lay(e.a, e.b);
                continue;
            }
            if (!lay(e.a, e.b)) {
                roadsOk = false;
                break;
            }
            uf[static_cast<size_t>(ra)] = rb;
            ++joined;
        }
        if (!roadsOk || joined != static_cast<int>(sites.size()) - 1) continue;

        out.cities = sites;
        out.ok = true;
        return out;
    }
    return out;
}

}  // namespace im
