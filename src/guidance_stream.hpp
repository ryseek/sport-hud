#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Observation only. No socket writes, display control or dependency on Session.
// The signed Manager tap provides Ethernet frames to one TCP destination port.
namespace guidance {
inline unsigned u16(const uint8_t* b) {
    return unsigned(b[0]) << 8 | b[1];
}
inline uint32_t u32(const uint8_t* b) {
    return uint32_t(u16(b)) << 16 | u16(b + 2);
}

struct Segment {
    uint32_t source, sequence;
    unsigned port, flags;
    const uint8_t* bytes;
    size_t size;
};

inline bool segment(const uint8_t* frame, size_t n, Segment& s) {
    if (n < 14 || n > 2040) return false;
    size_t at = u16(frame + 12) == 0x8100 ? 18 : 14;
    if (n < at + 20 || u16(frame + at - 2) != 0x0800) return false;
    const uint8_t* ip = frame + at;
    unsigned ih = (ip[0] & 15u) * 4, total = u16(ip + 2);
    if ((ip[0] >> 4) != 4 || ih < 20 || total < ih + 20 || total > n - at || (u16(ip + 6) & 0x3fff) ||
        ip[9] != 6 || u32(ip + 16) != 0xa030c760u)
        return false;
    const uint8_t* tcp = ip + ih;
    unsigned th = (tcp[12] >> 4) * 4;
    if (th < 20 || ih + th > total || u16(tcp + 2) != 30502 || !u16(tcp)) return false;
    s.source = u32(ip + 12);
    s.port = u16(tcp);
    s.sequence = u32(tcp + 4);
    s.flags = tcp[13];
    s.bytes = tcp + th;
    s.size = total - ih - th;
    return true;
}

enum Event { Ignore, Write, Starting, State, ClearList, Commit, Destination, Attach, Detach };

// Reassemble only the SOME/IP header and fixed model identifiers. For larger
// messages skip the body in place. No route labels, bitmaps or coordinates.
struct Message {
    uint8_t header[16], model[22];
    unsigned used, length;
    uint8_t state;
    uint32_t picture;
    bool empty;

    bool request() const {
        return u16(header) == 0xb006 && header[13] == 1 && header[14] == 0 && !header[15];
    }
    unsigned method() const { return u16(header + 2); }

    bool append(uint8_t byte) {
        if (used < 16) {
            header[used++] = byte;
            if (used == 16) {
                unsigned size = u32(header + 4);
                if (header[12] != 1 || size < 8 || size > 1024u * 1024u) return false;
                length = size + 8;
                empty = true;
                picture = 0;
            }
        } else {
            unsigned i = used++ - 16;
            if (!request()) return true;
            if (i < 22 && (method() == 9 || method() == 11 || method() == 12 || i < 4)) model[i] = byte;
            if (method() == 9 && model[8] == 33 && i == 30) state = byte;
            if (method() == 12 && i >= 22 && byte) empty = false;
            if (method() == 11 && i >= 35 && i < 39) picture = (picture << 8) | byte;
        }
        return true;
    }
    bool shape(unsigned bytes, unsigned type, unsigned tag) const {
        return length == 16 + bytes && model[8] == type && u32(model + 9) == bytes - 17 &&
               u32(model + 13) == tag && !memcmp(model + 4, model + 17, 5);
    }
    Event event() const {
        if (!request() || length < 20) return Ignore;
        switch (method()) {
        case 1:
            return Starting;
        case 2:
            return Ignore; // Resource inquiries do not establish ownership.
        case 4:
            return length == 20 ? Commit : Ignore;
        case 9:
            if (shape(59, 33, 2)) return State;
            if (shape(75, 17, 1)) return Destination;
            break;
        case 11:
            if (shape(71, 7, 6)) {
                if (picture == 0xffffffffu) return Detach;
                if (picture == 0x02000000u) return Attach;
            }
            break;
        case 12:
            if (shape(42, 32, 1) && empty) return ClearList;
            break;
        }
        return Write;
    }
};

// Each source endpoint and TCP lifetime has its own cursor. A sequence gap,
// reconnect or incomplete cancellation invalidates the candidate for that flow.
struct Flow {
    uint32_t source, next, last, handle, began;
    unsigned port, id, progress;
    bool active, own, haveState;
    uint8_t lastState;
    Message msg;

    bool cancelled(Event e, uint32_t now) {
        const uint32_t h = u32(msg.model);
        if (!h || h == 0xffffffffu || e == Starting || h != handle || now - began > 3000) progress = 0;
        if (e == State && msg.state == 7 && h && h != 0xffffffffu) {
            began = now;
            handle = h;
            progress = 1;
        } else if ((progress == 1 && e == State && msg.state == 5) ||
                   (progress == 2 && e == State && msg.state == 0) || (progress == 3 && e == ClearList) ||
                   (progress == 4 && e == Commit)) {
            ++progress;
        } else {
            bool complete = progress == 5 && e == Destination;
            progress = 0;
            return complete;
        }
        return false;
    }
};
} // namespace guidance
