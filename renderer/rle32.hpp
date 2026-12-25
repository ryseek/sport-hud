// 6WB HUD bitmap. Each scan line encodes its own runs of ABGR pixels.
#pragma once
#include "render.hpp"

namespace sport {
namespace mosthud {
struct Picture {
    enum { Part = 200, Limit = 255 * Part };
    uint8_t bytes[Limit];
    unsigned size;
};

inline uint32_t color32(const uint8_t* src, int x, int y, int width, int height) {
    // Limit the Classic drawing to the central area, away from the factory
    // speed unit. A black background would blank the unit even in the margin.
    const int fit = width == 250 ? 188 : 148;
    const int rows = height == 116 ? 112 : 89;
    x -= (width - fit) / 2;
    y -= (height - rows) / 2;
    if (x < 0 || x >= fit || y < 0 || y >= rows) return 0;
    int b = 0, g = 0, r = 0, n = 0;
    for (int j = y * Height / rows; j < (y + 1) * Height / rows; ++j)
        for (int i = x * Active / fit; i < (x + 1) * Active / fit; ++i) {
            const uint8_t* p = src + 4 * (j * Width + Left + i);
            b += p[0];
            g += p[1];
            r += p[2];
            ++n;
        }
    // Eight levels per channel keep smooth edges without a run per pixel.
    const unsigned color = ((b / n >> 5) << 16 | (g / n >> 5) << 8 | (r / n >> 5)) * 36;
    return color ? 0xff000000u | color : 0;
}

inline bool encode32(Picture& picture, const uint8_t* src, bool nbt) {
    const int width = nbt ? 184 : 250, height = nbt ? 89 : 116;
    picture.size = 0;
    uint8_t* data = picture.bytes;
    data[0] = data[2] = 0;
    data[1] = uint8_t(width);
    data[3] = uint8_t(height);
    unsigned at = 4;
    for (int y = 0; y < height; ++y) {
        uint32_t prev = 0;
        unsigned count = 0;
        for (int x = 0; x <= width; ++x) {
            uint32_t pixel = x == width ? 0 : color32(src, x, y, width, height);
            if (count && (pixel != prev || count == 127 || x == width)) {
                if (at + 5 > Picture::Limit) return false;
                data[at++] = uint8_t(128 + count);
                for (int shift = 24; shift >= 0; shift -= 8) data[at++] = uint8_t(prev >> shift);
                count = 0;
            }
            prev = pixel;
            ++count;
        }
    }
    while ((at - 4) % 8) {
        if (at == Picture::Limit) return false;
        data[at++] = 0;
    }
    picture.size = at;
    return true;
}
} // namespace mosthud
} // namespace sport
