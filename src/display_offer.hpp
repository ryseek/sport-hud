#pragma once
#include "guidance_stream.hpp"

namespace guidance {
// A DisplaySink offer identifies the video transport, not the selected screen.
// The video renderer must still verify the destination and size before drawing.
struct DisplayOffer {
    uint32_t received, lifetime;
    bool enabled;

    bool live(uint32_t now) const { return enabled && now - received < lifetime; }

    // UDP 30490, Manager tap rule 1. Accept only the known KOMBI's SOME/IP-SD
    // OfferService for B009 instance 1 with a referenced TCP endpoint. Offers
    // can share a packet and its option table with other, unrelated services.
    void receive(const uint8_t* b, size_t n, uint32_t now) {
        if (n < 4 || b[0] != 1 || b[2] != 1) return;
        if (b[1] == 0x81) {
            enabled = n == 4 && b[3] == 1;
            lifetime = 0;
            return;
        }
        const uint32_t kombi = 0xa030c760u;
        if (!enabled || b[1] != 0x82 || b[3] || n < 38 || n > 1482 || u32(b + 4) != kombi ||
            u16(b + 8) != 30490)
            return;
        const uint8_t* sd = b + 10;
        size_t length = n - 10;
        if (u32(sd) != 0xffff8100u || u32(sd + 4) != length - 8 || u32(sd + 12) != 0x01010200u) return;
        unsigned entries = u32(sd + 20);
        if (entries % 16 || entries > length - 28 || u32(sd + 24 + entries) != length - 28 - entries)
            return;
        const uint8_t* offer = 0;
        for (unsigned i = 0; i < entries; i += 16) {
            const uint8_t* e = sd + 24 + i;
            if (e[0] != 1 || u16(e + 4) != 0xb009 || u16(e + 6) != 1 || e[8] != 1) continue;
            if (offer) {
                lifetime = 0;
                return;
            }
            offer = e;
        }
        if (!offer) return;
        lifetime = 0;
        unsigned ttl = u32(offer + 8) & 0xffffffu;
        if (!ttl) return; // StopOfferService
        unsigned first = offer[1], end = first + (offer[3] >> 4);
        unsigned second = offer[2], last = second + (offer[3] & 15);
        bool endpoint = false;
        unsigned count = 0;
        for (size_t pos = 28 + entries; pos < length; ++count) {
            if (length - pos < 3) return;
            const uint8_t* option = sd + pos;
            size_t bytes = 3 + u16(option);
            if (bytes > length - pos) return;
            if ((count >= first && count < end) || (count >= second && count < last)) {
                if (option[2] == 4 && bytes == 12 && option[9] == 6) {
                    if (u32(option + 4) != kombi || u16(option + 10) != 30503) return;
                    endpoint = true;
                }
            }
            pos += bytes;
        }
        if (!endpoint || (end != first && end > count) || (last != second && last > count)) return;
        received = now;
        lifetime = ttl > 3 ? 3000 : ttl * 1000;
    }
};
} // namespace guidance
