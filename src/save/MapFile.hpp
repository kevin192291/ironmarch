#pragma once
// Map files: a map as JSON, to play again or to share. They live in the "maps" folder (see
// Paths.hpp). docs/MAP_FORMAT.md describes the format.

#include <string>

#include "world/MapGen.hpp"

namespace im {

std::string mapToJson(const MapData& m);
// Files come from other people too, so everything in them is checked. `error` says what is wrong.
bool mapFromJson(MapData& m, const std::string& json, std::string* error = nullptr);

bool saveMapFile(const MapData& m, const std::string& path);
bool loadMapFile(MapData& m, const std::string& path, std::string* error = nullptr);

}  // namespace im
