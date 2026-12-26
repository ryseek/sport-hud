#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace sport {
namespace mosthud {
inline unsigned le16(const uint8_t* b) {
    return b[0] | unsigned(b[1]) << 8;
}
inline unsigned be16(const uint8_t* b) {
    return unsigned(b[0]) << 8 | b[1];
}
inline uint32_t le32(const uint8_t* b) {
    return le16(b) | uint32_t(le16(b + 2)) << 16;
}

// The instrument panel sends a picture-format change to navigation. These
// two records were observed with the same picture handles on a real F30.
// They are reasons to remeasure, never permission to start drawing.
enum Destination { Unknown, Windshield, Instruments, Other };
inline Destination destination(const uint8_t* p, int n) {
    const uint8_t hud[] = {1, 0, 0x5e, 0, 0xb8, 3};
    const uint8_t cluster[] = {1, 0, 0xa0, 0, 0xe2, 2};
    if (n != 6) return Other;
    if (!memcmp(p, hud, 6)) return Windshield;
    if (!memcmp(p, cluster, 6)) return Instruments;
    return Other;
}
inline const char* destinationName(Destination d) {
    return d == Windshield ? "hud" : d == Instruments ? "cluster" : "unknown";
}
inline bool routeNotice(const uint8_t* b) {
    return b[8] == 0x52 && !b[9] && le16(b + 10) == 0xcff && b[3] == 2;
}

// Dedicated receive-only run. Never retain text, coordinates, street names,
// raw telegrams or identifiers. Only report terminal roles and dimensions.
struct Observer {
    unsigned nodes[2], swaps, gaps, rows;
    Destination last;
    void receive(const uint8_t* b, int n) {
        if (n < 4 || b[0] != 1) return;
        if (b[1] == 1) {
            if (n == 12 && b[4] != 4) {
                nodes[0] = nodes[1] = 0;
                last = Unknown;
            }
            return;
        }
        if (b[1] == 2) {
            if (n < 8 || le32(b + 4) > 1000 || unsigned(n) != 8 + 4 * le32(b + 4)) return;
            unsigned found[2] = {};
            for (int i = 8; i < n; i += 4) {
                unsigned key = le16(b + i + 2);
                if (key != 0x8200 && key != 0x8202) continue;
                unsigned address = le16(b + i);
                unsigned& slot = found[key == 0x8202];
                if (address < 256 || address >= 0x5000 || (slot && slot != address)) {
                    ++gaps;
                    nodes[0] = nodes[1] = 0;
                    return;
                }
                slot = address;
            }
            if (found[0] != nodes[0]) last = Unknown;
            nodes[0] = found[0];
            nodes[1] = found[1];
            if (rows < 100) {
                ++rows;
                printf("HUD_OBSERVE registry 82/00=%u 82/02=%u\n", !!nodes[0], !!nodes[1]);
            }
            return;
        }
        if (b[1] != 3 || n < 24 || n != 24 + int(le16(b + 20)) || le16(b + 22)) return;
        if (le32(b + 16)) ++gaps;
        unsigned src = le16(b + 4);
        const uint8_t* p = b + 24;
        if (!src || rows >= 100) return;
        if (routeNotice(b) && src == nodes[0]) {
            Destination route = destination(p, n - 24);
            if (route != last) {
                last = route;
                ++rows;
                printf("HUD_OBSERVE route=%s\n", destinationName(route));
            }
            return;
        }
        if (b[8] != 0x82 || (b[9] != 0 && b[9] != 2) || b[3] != 13 || src != nodes[b[9] == 2]) return;
        unsigned f = le16(b + 10);
        if (f == 0x20e && n == 28) {
            ++swaps;
            printf("HUD_OBSERVE instance=%u swap=%u->%u\n", b[9], be16(p), be16(p + 2));
        } else if (f == 0x204 && n == 27 && p[2] <= 1) {
            printf("HUD_OBSERVE instance=%u handle=%u visible=%u\n", b[9], be16(p), p[2]);
        } else if (f == 0xc04 && (n == 30 || (n == 31 && p[2] == 1))) {
            printf("HUD_OBSERVE instance=%u handle=%u size=%ux%u\n", b[9], be16(p), be16(b + n - 4),
                   be16(b + n - 2));
        } else
            return;
        ++rows;
    }
};
} // namespace mosthud
} // namespace sport
