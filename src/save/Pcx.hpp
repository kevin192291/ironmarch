#pragma once
// Reads PCX pictures with 256 colours, the format old tile sets come in.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace im {

struct Pcx {
    int w = 0, h = 0;
    std::vector<uint8_t> pixels;                    // palette numbers, row by row
    std::array<std::array<uint8_t, 3>, 256> palette{};  // red, green, blue

    uint8_t at(int x, int y) const { return pixels[static_cast<size_t>(y * w + x)]; }
};

// False if `data` is not such a picture, or is cut short.
bool readPcx(const std::string& data, Pcx& out);

}  // namespace im
