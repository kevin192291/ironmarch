#pragma once
// Where files live: the fonts, and the data folder for saves and the Hall of Fame.

#include <string>
#include <vector>

namespace im {

std::string assetDir();               // folder holding fonts/
std::string dataDir();                // ~/.local/share/ironmarch (created on demand)
std::string savePath(const std::string& slot);  // e.g. "autosave" -> .../autosave.sav
std::string mapsDir();                // the "maps" folder in dataDir(), created on demand
std::vector<std::string> listMaps();  // the .json files in it, by name, without the folder
// A path in mapsDir() for a new map, "Kestmark-640x480.json", that no file has yet.
std::string newMapPath(const std::string& name, int w, int h);
// The first .Set file in the "tilesets" folder of dataDir(), or "": pictures to use in place of the game's own.
std::string tileSetPath();
bool fileExists(const std::string& path);

}  // namespace im
