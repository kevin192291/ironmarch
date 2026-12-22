#pragma once
// Where files live: the fonts, and the data folder for saves and the Hall of Fame.

#include <string>

namespace im {

std::string assetDir();               // folder holding fonts/
std::string dataDir();                // ~/.local/share/ironmarch (created on demand)
std::string savePath(const std::string& slot);  // e.g. "autosave" -> .../autosave.sav
bool fileExists(const std::string& path);

}  // namespace im
