#include "save/Paths.hpp"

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

bool fileExists(const std::string& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

}  // namespace im
