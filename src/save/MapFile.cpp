#include "save/MapFile.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "core/Constants.hpp"

namespace im {

namespace {

using nlohmann::json;

constexpr const char* kFormat = "ironmarch-map";
constexpr int kVersion = 2;  // 2 added mines, bridges, swamp and snow; version 1 still loads
constexpr const char* kLetters = "wpfhmdsn";  // in Terrain order; a capital letter has a road
constexpr const char* kMineNames[] = {"gold", "coal", "wood"};  // in MineKind order
constexpr int kSmallestSide = 20;           // made by hand, maps may be smaller than random ones
constexpr std::uintmax_t kMaxBytes = 64u << 20;

std::string quoted(const std::string& s) { return json(s).dump(-1, ' ', false, json::error_handler_t::replace); }

// Names are drawn on screen and written into saves: plain, one line, not too long.
std::string cleanName(const std::string& s, const std::string& fallback) {
    std::string out;
    for (char c : s)
        if (static_cast<unsigned char>(c) >= 32 && c != 127) out.push_back(c);
    if (out.size() > 40) {
        out.resize(40);
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back();  // not half a character
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80)) out.pop_back();
    }
    return out.empty() ? fallback : out;
}

}  // namespace

std::string mapToJson(const MapData& m) {
    // Written by hand so that each row of the map is one line, and the file reads like the map.
    std::string o;
    o.reserve(static_cast<size_t>(m.map.size() + m.map.h * 8) + m.cities.size() * 64 + 512);
    o += "{\n  \"format\": \"" + std::string(kFormat) + "\",\n  \"version\": " + std::to_string(kVersion);
    o += ",\n  \"name\": " + quoted(m.name);
    o += ",\n  \"width\": " + std::to_string(m.map.w) + ",\n  \"height\": " + std::to_string(m.map.h);
    o += ",\n  \"legend\": \"w water, p plains, f forest, h hills, m mountains, d sand, s swamp, n snow; a capital letter has a road (W: a bridge)\"";
    o += ",\n  \"cities\": [";
    for (size_t i = 0; i < m.cities.size(); ++i) {
        const CitySite& c = m.cities[i];
        o += (i ? ",\n    " : "\n    ");
        o += "{\"name\": " + quoted(c.name) + ", \"x\": " + std::to_string(c.pos.x) + ", \"y\": " + std::to_string(c.pos.y) +
             ", \"size\": " + std::to_string(c.size) + "}";
    }
    o += "\n  ],\n  \"mines\": [";
    for (size_t i = 0; i < m.mines.size(); ++i) {
        const MineSite& s = m.mines[i];
        o += (i ? ",\n    " : "\n    ");
        o += "{\"kind\": \"" + std::string(kMineNames[static_cast<int>(s.kind)]) + "\", \"x\": " + std::to_string(s.pos.x) + ", \"y\": " + std::to_string(s.pos.y) + "}";
    }
    o += "\n  ],\n  \"rows\": [";
    for (int y = 0; y < m.map.h; ++y) {
        o += y ? ",\n    \"" : "\n    \"";
        for (int x = 0; x < m.map.w; ++x) {
            const Tile& t = m.map.at({x, y});
            const char c = kLetters[static_cast<int>(t.terrain)];
            o.push_back(t.road ? static_cast<char>(c - 'a' + 'A') : c);
        }
        o.push_back('"');
    }
    o += "\n  ]\n}\n";
    return o;
}

bool mapFromJson(MapData& out, const std::string& text, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    try {
        const json j = json::parse(text);
        if (!j.is_object() || j.value("format", "") != kFormat) return fail("it is not an Ironmarch map.");
        const int version = j.at("version").get<int>();
        if (version < 1 || version > kVersion) return fail("it was made by another version of Ironmarch.");
        MapData m;
        m.name = cleanName(j.value("name", ""), "Unnamed");
        const long long w = j.at("width").get<long long>(), h = j.at("height").get<long long>();
        if (w < kSmallestSide || h < kSmallestSide || w > kMaxMapSide || h > kMaxMapSide)
            return fail("its size must be " + std::to_string(kSmallestSide) + " to " + std::to_string(kMaxMapSide) + " tiles a side.");
        m.map.resize(static_cast<int>(w), static_cast<int>(h));
        const json& rows = j.at("rows");
        if (!rows.is_array() || rows.size() != static_cast<size_t>(h)) return fail("it has the wrong number of rows.");
        Map::Tiles& tiles = m.map.editTiles();
        size_t i = 0;
        for (const json& row : rows) {
            const std::string& line = row.get_ref<const std::string&>();
            if (line.size() != static_cast<size_t>(w)) return fail("one of its rows has the wrong length.");
            for (char c : line) {
                const bool road = c >= 'A' && c <= 'Z';
                const char* at = std::char_traits<char>::find(kLetters, static_cast<size_t>(Terrain::Count), road ? static_cast<char>(c - 'A' + 'a') : c);
                if (!at) return fail("it has an unknown kind of terrain.");
                Tile& t = tiles[i++];
                t.terrain = static_cast<Terrain>(at - kLetters);
                t.road = road;
            }
        }
        const json& cities = j.at("cities");
        if (!cities.is_array() || cities.empty()) return fail("it has no cities.");
        for (const json& c : cities) {
            const long long x = c.at("x").get<long long>(), y = c.at("y").get<long long>(), size = c.value("size", 1LL);
            if (x < 0 || y < 0 || x >= w || y >= h || size < 1 || size > 3) return fail("one of its cities is not valid.");
            const P p{static_cast<int>(x), static_cast<int>(y)};
            Tile& t = m.map.edit(p);
            if (t.terrain == Terrain::Water || t.terrain == Terrain::Mountains) return fail("one of its cities is on water or a mountain.");
            if (t.city >= 0) return fail("two of its cities are on the same tile.");
            t.city = static_cast<int32_t>(m.cities.size());
            t.road = false;
            m.cities.push_back({p, static_cast<int>(size), cleanName(c.value("name", ""), "City " + std::to_string(m.cities.size() + 1))});
        }
        if (j.contains("mines")) {
            const json& mines = j.at("mines");
            if (!mines.is_array()) return fail("its list of mines is not valid.");
            for (const json& c : mines) {
                const long long x = c.at("x").get<long long>(), y = c.at("y").get<long long>();
                const std::string& kind = c.at("kind").get_ref<const std::string&>();
                int k = 0;
                while (k < static_cast<int>(MineKind::Count) && kind != kMineNames[k]) ++k;
                if (x < 0 || y < 0 || x >= w || y >= h || k == static_cast<int>(MineKind::Count)) return fail("one of its mines is not valid.");
                const P p{static_cast<int>(x), static_cast<int>(y)};
                Tile& t = m.map.edit(p);
                if (t.terrain == Terrain::Water || t.city >= 0 || t.mine >= 0) return fail("one of its mines is on water, a city or another mine.");
                t.mine = static_cast<int32_t>(m.mines.size());
                t.road = false;
                m.mines.push_back({p, static_cast<MineKind>(k)});
            }
        } else {
            // Made before there were mines: put some in, always the same ones for the same map.
            Rng rng(static_cast<uint64_t>(w) * 31u + static_cast<uint64_t>(h) + m.cities.size() * 1009u);
            placeMines(m, rng);
        }
        out = std::move(m);
        return true;
    } catch (const json::exception&) {
        return fail("the file is damaged or incomplete.");
    }
}

bool saveMapFile(const MapData& m, const std::string& path) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        const std::string data = mapToJson(m);
        f.write(data.data(), static_cast<std::streamsize>(data.size()));
        f.close();
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

bool loadMapFile(MapData& m, const std::string& path, std::string* error) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() < 0) {
        if (error) *error = "the file cannot be read.";
        return false;
    }
    if (static_cast<std::uintmax_t>(f.tellg()) > kMaxBytes) {
        if (error) *error = "the file is too large to be a map.";
        return false;
    }
    f.seekg(0);
    std::stringstream ss;
    ss << f.rdbuf();
    return mapFromJson(m, ss.str(), error);
}

}  // namespace im
