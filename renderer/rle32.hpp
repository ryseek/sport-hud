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

// Offsets in the full bitmap that align the 120 x 72 dial with the
// independently positioned icon surface. Keep all other pixels transparent.
struct Canvas {
    int width, height, left, top;
    Canvas(bool nbt, bool wide)
        : width(wide  ? 286
                : nbt ? 184
                      : 250),
          height(wide  ? (nbt ? 115 : 150)
                 : nbt ? 89
                       : 116),
          left(wide  ? (nbt ? 116 : 121)
               : nbt ? 32
                     : 92),
          top(wide  ? (nbt ? 22 : 53)
              : nbt ? 0
                    : 22) {}
};
inline uint32_t color32(const uint8_t* src, int x, int y, const Canvas& area) {
    x -= area.left;
    y -= area.top;
    if (x < 0 || x >= 120 || y < 0 || y >= 72) return 0;
    const int fit = 120, rows = 72;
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

inline bool encode32(Picture& picture, const uint8_t* src, bool nbt, bool wide = false) {
    const Canvas area(nbt, wide);
    const int width = area.width, height = area.height;
    picture.size = 0;
    uint8_t* data = picture.bytes;
    data[0] = uint8_t(width >> 8);
    data[2] = uint8_t(height >> 8);
    data[1] = uint8_t(width);
    data[3] = uint8_t(height);
    unsigned at = 4;
    for (int y = 0; y < height; ++y) {
        uint32_t prev = 0;
        unsigned count = 0;
        for (int x = 0; x <= width; ++x) {
            uint32_t pixel = x == width ? 0 : color32(src, x, y, area);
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
