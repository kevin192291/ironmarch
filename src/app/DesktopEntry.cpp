#include "app/DesktopEntry.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "save/Paths.hpp"
#include "ui/Art.hpp"

namespace fs = std::filesystem;

namespace im {

namespace {

// Every pixel becomes a square of `factor` pixels, so the picture stays crisp.
sf::Image enlarge(const sf::Image& small, unsigned factor) {
    sf::Image large(small.getSize() * factor, sf::Color::Transparent);
    for (unsigned y = 0; y < large.getSize().y; ++y)
        for (unsigned x = 0; x < large.getSize().x; ++x) large.setPixel({x, y}, small.getPixel({x / factor, y / factor}));
    return large;
}

// A path as the Exec line wants it.
std::string quoted(const std::string& path) {
    std::string out = "\"";
    for (char c : path) {
        if (c == '\\') out += "\\\\\\\\";
        else if (c == '"' || c == '`' || c == '$') out += std::string("\\\\") + c;
        else if (c == '%') out += "%%";
        else out += c;
    }
    return out + "\"";
}

}  // namespace

bool installDesktopEntry(const Art& art) {
    std::error_code ec;
    const fs::path program = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return false;
    const fs::path share = fs::path(dataDir()).parent_path();

    const sf::Image icon = art.appIcon();
    for (unsigned factor : {1u, 2u, 4u, 8u}) {
        const std::string size = std::to_string(icon.getSize().x * factor);
        const fs::path dir = share / "icons" / "hicolor" / (size + "x" + size) / "apps";
        fs::create_directories(dir, ec);
        if (!enlarge(icon, factor).saveToFile(dir / "ironmarch.png")) return false;
    }

    const fs::path entry = share / "applications" / "ironmarch.desktop";
    fs::create_directories(entry.parent_path(), ec);
    std::ofstream out(entry);
    out << "[Desktop Entry]\n"
           "Type=Application\n"
           "Name=Ironmarch\n"
           "Comment=Claim the cities. Build the army. Hold the land.\n"
           "Exec=" << quoted(program.string()) << "\n"
           "Icon=ironmarch\n"
           "Terminal=false\n"
           "Categories=Game;StrategyGame;\n"
           "StartupWMClass=ironmarch\n";
    out.close();
    if (!out) return false;
    std::printf("Ironmarch is in the application menu now (%s).\n", entry.c_str());
    return true;
}

}  // namespace im
