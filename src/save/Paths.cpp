#include "save/Paths.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace im {

std::string assetDir() {
    std::error_code ec;
    const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) {
        const fs::path p = exe.parent_path() / "assets";
        if (fs::exists(p / "fonts", ec)) return p.string();
    }
#ifdef IRONMARCH_SOURCE_ASSETS
    return IRONMARCH_SOURCE_ASSETS;
#else
    return "assets";
#endif
}

std::string dataDir() {
    fs::path base;
    if (const char* x = std::getenv("XDG_DATA_HOME"); x && *x) base = x;
    else if (const char* h = std::getenv("HOME"); h && *h) base = fs::path(h) / ".local" / "share";
    else base = ".";
    const fs::path dir = base / "ironmarch";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir.string();
}

std::string savePath(const std::string& slot) { return (fs::path(dataDir()) / (slot + ".sav")).string(); }

std::string mapsDir() {
    const fs::path dir = fs::path(dataDir()) / "maps";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir.string();
}

std::vector<std::string> listMaps() {
    std::vector<std::string> out;
    std::error_code ec;
    for (fs::directory_iterator it(mapsDir(), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".json") out.push_back(it->path().filename().string());
    std::sort(out.begin(), out.end());
    return out;
}

std::string newMapPath(const std::string& name, int w, int h) {
    std::string base;
    for (char c : name)
        if (std::isalnum(static_cast<unsigned char>(c))) base.push_back(c);
    base = (base.empty() ? "Map" : base) + "-" + std::to_string(w) + "x" + std::to_string(h);
    const fs::path dir = mapsDir();
    fs::path p = dir / (base + ".json");
    for (int k = 2; fileExists(p.string()); ++k) p = dir / (base + "-" + std::to_string(k) + ".json");
    return p.string();
}

std::string tileSetPath() {
    std::vector<std::string> found;
    std::error_code ec;
    for (fs::directory_iterator it(fs::path(dataDir()) / "tilesets", ec), end; !ec && it != end; it.increment(ec)) {
        std::string ext = it->path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".set") found.push_back(it->path().string());
    }
    return found.empty() ? "" : *std::min_element(found.begin(), found.end());
}

bool fileExists(const std::string& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

}  // namespace im
