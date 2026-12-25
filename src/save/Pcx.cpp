#include "save/Pcx.hpp"

namespace im {

bool readPcx(const std::string& data, Pcx& out) {
    constexpr size_t kHeader = 128, kPalette = 769;
    if (data.size() < kHeader + kPalette) return false;
    const auto byte = [&](size_t i) { return static_cast<uint8_t>(data[i]); };
    const auto word = [&](size_t i) { return byte(i) | byte(i + 1) << 8; };
    // Maker, run-length coding, 8 bits a pixel, one plane.
    if (byte(0) != 10 || byte(2) != 1 || byte(3) != 8 || byte(65) != 1) return false;
    const int w = word(8) - word(4) + 1, h = word(10) - word(6) + 1, stride = word(66);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || stride < w) return false;
    const size_t end = data.size() - kPalette;
    if (byte(end) != 12) return false;
    out.w = w;
    out.h = h;
    out.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    const size_t total = static_cast<size_t>(stride) * static_cast<size_t>(h);
    size_t at = kHeader;
    for (size_t n = 0; n < total;) {
        if (at >= end) return false;
        uint8_t v = byte(at++);
        int run = 1;
        if (v >= 0xC0) {
            run = v & 0x3F;
            if (at >= end) return false;
            v = byte(at++);
        }
        for (; run > 0 && n < total; --run, ++n) {
            const size_t x = n % static_cast<size_t>(stride), y = n / static_cast<size_t>(stride);
            if (x < static_cast<size_t>(w)) out.pixels[y * static_cast<size_t>(w) + x] = v;
        }
    }
    for (size_t i = 0; i < 256; ++i)
        for (size_t k = 0; k < 3; ++k) out.palette[i][k] = byte(end + 1 + i * 3 + k);
    return true;
}

}  // namespace im
