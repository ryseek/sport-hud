// Display-only MOST client for the stock F-series HUD. Private to the existing
// renderer process. No direct DSI client, coding, route selection or raw network.
#pragma once
#include "channel.hpp"
#include "session.hpp"
#include "rle32.hpp"
#include "wa_dials.hpp"
#include <signal.h>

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
inline void put16(uint8_t* b, unsigned v) {
    b[0] = uint8_t(v);
    b[1] = uint8_t(v >> 8);
}

// Manager's MOST v1 datagrams. Only one request may be outstanding. A
// transport RESULT is not a terminal ACK and can arrive in either order.
struct Link {
    int fd;
    Channel* channel;
    const volatile int* interrupted;
    pid_t parent;
    unsigned self, node;
    uint32_t serial, lastSend;
    Transport output;
    bool displaced, panel, wide;
    unsigned visible, touched, waWidth;
    // Both instances can be registered on the same cluster. Keep one
    // consistent snapshot for the entire automatic session.
    unsigned nodes[2];
    bool automatic, registryLocked;
    bool wb() const { return output == WbNbt || output == WbClassic; }
    uint8_t instance() const { return output == WbNbt ? 2 : 0; }
    uint8_t frame() const { return !wb() ? 1 : instance() ? 38 : 16; }
    uint8_t first() const { return !wb() ? 5 : instance() ? 44 : 19; }
    // Require a coherent frame and a pair of backing images for 6WB.
    // F10/F25 advertises larger surfaces than F3x on both layouts.
    bool matchesSize(unsigned handle, unsigned w, unsigned h) {
        if (!wb()) {
            // Match both compact guidance buffers. These sizes describe
            // the drawing area, not the cluster model or the projector.
            if (handle == 5) {
                if (!((w == 120 && h == 72) || ((w == 126 || w == 128) && h == 77))) return false;
                waWidth = w;
                return true;
            }
            return handle == 6 && waWidth && w == waWidth && h == (w == 120 ? 72u : 77u);
        }
        if (handle == frame()) {
            wide = w == 286 && h == 185;
            return wide || (w == (instance() ? 256u : 252u) && h == 116);
        }
        if (handle != first() && handle != first() + 1u) return false;
        if (wide) return w == 286 && h == (instance() ? 115u : 150u);
        return instance() ? w == 184 && h == 89 : w == 250 && h == 116;
    }
    enum {
        Show = 0x204,
        Swap = 0x20e,
        Pen = 0x219,
        Color = 0x21b,
        Polygon = 0x21d,
        Erase = 0x220,
        Size = 0xc04,
        Image = 0xc05,
        Step = 0xc07
    };
    struct Request {
        unsigned method, handle, part;
        bool sent, answered;
    };
    struct Dimensions {
        unsigned width, height;
        bool is(unsigned w, unsigned h) const { return width == w && height == h; }
    };
    Dimensions* probe;

    int receive(const uint8_t* b, int n, Request* q) {
        if (n < 4 || b[0] != 1) return MostLost;
        if (b[1] == 1) {
            if (n != 12 || b[4] > 4 || le32(b + 8)) return MostLost;
            unsigned address = b[4] == 4 ? le16(b + 6) : 0;
            if (self && address != self) return MostLost;
            self = address;
        } else if (b[1] == 2) {
            if (n < 8 || le32(b + 4) > 1000 || unsigned(n) != 8 + 4 * le32(b + 4)) return MostLost;
            unsigned found[2] = {};
            for (int i = 8; i < n; i += 4) {
                unsigned key = le16(b + i + 2);
                if (key != 0x8200 && key != 0x8202) continue;
                if (!automatic && key != (0x8200u | instance())) continue;
                unsigned& slot = found[key == 0x8202];
                unsigned address = le16(b + i);
                if (address < 256 || address >= 0x5000 || (slot && slot != address)) return MostLost;
                slot = address;
            }
            if (automatic) {
                if (registryLocked && (nodes[0] != found[0] || nodes[1] != found[1])) return MostLost;
                nodes[0] = found[0];
                nodes[1] = found[1];
            } else {
                unsigned current = found[instance() == 2];
                if (node && current != node) return MostLost;
                node = current;
            }
        } else if (b[1] == 4) {
            if (n != 12) return MostLost;
            if (q && le32(b + 4) == serial) {
                if (b[8]) return MostRejected;
                q->sent = true;
            }
        } else if (b[1] == 3) {
            if (n < 24 || n != 24 + int(le16(b + 20)) || le16(b + 22) || le32(b + 16)) return MostLost;
            if (b[8] != 0x82 || (b[9] != 0 && b[9] != 2)) return 0;
            unsigned src = le16(b + 4), dst = le16(b + 6), method = le16(b + 10);
            if (b[3] <= 8 && b[3] != 1 && src != self && method != Size &&
                (method >= 0x200 && method <= 0xc09))
                return MostBusy;
            if (b[9] != instance() || src != node || dst != self) return 0;
            // A terminal refusal for a vector call can arrive after the host
            // already returned its send result. Stop before the next swap.
            if (!wb() && (b[3] == 15 || b[3] == 9) &&
                (method == Swap || method == Pen || method == Color || method == Polygon ||
                 method == Erase || method == Show))
                return MostRejected;
            if (!q || method != q->method) return 0;
            if (b[3] == 15 || b[3] == 9) return MostRejected;
            if (b[3] != 13 || n < 26 || be16(b + 24) != q->handle) return 0;
            if (method == Size) {
                if (n != 30 && (n != 31 || b[26] != 1)) return MostRejected;
                unsigned w = be16(b + n - 4), h = be16(b + n - 2);
                printf("HUD_MOST size instance=%u handle=%u width=%u height=%u\n", instance(), q->handle, w,
                       h);
                if (probe) {
                    if (q->answered && !probe->is(w, h)) return UnsupportedSink;
                    probe->width = w;
                    probe->height = h;
                } else if (!matchesSize(q->handle, w, h))
                    return UnsupportedSink;
            } else if (method == Image) {
                if (n != 28 || b[26]) return MostRejected;
                if (b[27] != q->part) return 0;
            }
            q->answered = true;
        } else
            return MostLost;
        return 0;
    }

    int poll(Request* q = 0, bool cleanup = false) {
        for (int i = 0; i < 64; ++i) {
            uint8_t data[4121];
            ssize_t n = read(fd, data, sizeof(data));
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            int rc = n <= 0 || n >= ssize_t(sizeof(data)) ? MostLost : receive(data, int(n), q);
            if (rc) {
                if (rc == MostLost || rc == MostBusy) displaced = true;
                return rc;
            }
            if (i == 63) {
                displaced = true;
                return MostBusy;
            }
        }
        if (relinquishOnly(channel->intervention)) {
            displaced = true;
            return MostBusy;
        }
        if (!cleanup) {
            if (*interrupted || channel->stopRequested || channel->intervention ||
                (parent > 0 && getppid() != parent))
                return Cancelled;
            if (now() - channel->published > 1000 || channel->gear != 3) return StaleChannel;
        }
        return 0;
    }

    int send(unsigned method, const uint8_t* payload, unsigned length, bool cleanup = false) {
        if (automatic && method != Size && !channel->linkVerified) return ChooseTransport;
        if (length > Picture::Part + 10 || length < 2 || !self || !node || displaced) return MostLost;
        while (now() - lastSend < 12) usleep(2000);
        int rc = poll(0, cleanup);
        if (rc) return rc;
        uint8_t wire[24 + 10 + Picture::Part] = {1, 0x81, 0, 6};
        put16(wire + 6, node);
        wire[8] = 0x82;
        wire[9] = instance();
        put16(wire + 10, method);
        ++serial;
        put16(wire + 16, serial);
        put16(wire + 18, serial >> 16);
        put16(wire + 20, length);
        memcpy(wire + 24, payload, length);
        if (write(fd, wire, length + 24) != ssize_t(length + 24)) return MostLost;
        if (method == Show && payload[2]) {
            if (payload[1] == frame())
                panel = true;
            else
                visible |= 1u << (payload[1] - first());
        }
        lastSend = now();
        Request request = {method, be16(payload), method == Image ? unsigned(payload[7]) : 0u, false,
                           method != Size && method != Image};
        while (now() - lastSend < (cleanup ? 250u : method == Size ? (wb() ? 1500u : 8000u) : 800u)) {
            rc = poll(&request, cleanup);
            if (rc) return rc;
            if (request.sent && request.answered) return 0;
            usleep(4000);
        }
        return method == Size ? NoSize : MostStale;
    }
    int size(uint8_t handle, Dimensions* raw = 0) {
        const uint8_t payload[] = {0, handle};
        probe = raw;
        int rc = send(Size, payload, sizeof(payload));
        probe = 0;
        return rc;
    }
    int verifySizes() {
        int rc = wb() ? size(frame()) : 0;
        if (!rc) rc = size(first());
        if (!rc) rc = size(first() + 1);
        return rc;
    }
    int identify() {
        if ((nodes[0] && nodes[1] && nodes[0] != nodes[1]) || nodes[0] == self || nodes[1] == self)
            return ChooseTransport;
        registryLocked = true;
        // Inspect both advertised terminals before committing. A positive
        // zero-size answer means an absent surface. Silence proves nothing.
        Dimensions nbt = {}, icon = {};
        int rc;
        if (nodes[1]) {
            output = WbNbt;
            node = nodes[1];
            rc = size(frame(), &nbt);
            if (rc) return rc;
        }
        if (nodes[0]) {
            output = F30Wa;
            node = nodes[0];
            rc = size(5, &icon);
            if (rc) return rc;
        }
        if (!nbt.is(0, 0)) {
            if (!icon.is(0, 0)) return ChooseTransport;
            output = WbNbt;
            node = nodes[1];
            if (!matchesSize(frame(), nbt.width, nbt.height)) return UnsupportedSink;
            rc = size(first());
            return rc ? rc : size(first() + 1);
        }
        if (!nodes[0] || icon.is(0, 0)) return ChooseTransport;
        Dimensions second = {};
        rc = size(6, &second);
        if (rc) return rc;
        if (!second.is(icon.width, icon.height)) return UnsupportedSink;
        if (icon.is(120, 72)) {
            waWidth = icon.width;
            return 0;
        }
        // 126x77 is also accepted by the manual 6WA renderer. Require the
        // matching Classic parent and both bitmap buffers as well.
        if (!icon.is(126, 77) && !icon.is(116, 116)) return ChooseTransport;
        output = WbClassic;
        rc = verifySizes();
        if (!rc && wide != icon.is(116, 116)) return UnsupportedSink;
        return rc;
    }
    int prepare() {
        const int flags = fcntl(fd, F_GETFL);
        if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK)) return NoMost;
        automatic = output == Auto;
        uint32_t began = now();
        do {
            int rc = poll();
            if (rc) return rc;
            if (self && (automatic ? nodes[0] || nodes[1] : node != 0)) break;
            usleep(10000);
        } while (now() - began < 5000);
        if (!automatic && (!self || !node || self == node)) return NoTerminal;
        int rc = automatic ? (self && (nodes[0] || nodes[1]) ? identify() : NoTerminal) : verifySizes();
        if (automatic && rc) {
            printf("HUD_MOST auto=unresolved code=%d reason=%s\n", rc, resultLabel(rc));
            if (rc == UnsupportedSink || rc == NoTerminal || rc == NoSize || rc == MostRejected)
                return ChooseTransport;
        }
        if (!rc) {
            printf("HUD_MOST selection=%s profile=%s\n", automatic ? "auto" : "manual",
                   transportName(output));
            channel->mostProfile = output;
            barrier();
            channel->linkVerified = 1;
        }
        return rc;
    }
    int show(uint8_t handle, bool on, bool cleanup = false) {
        const uint8_t payload[] = {0, handle, uint8_t(on)};
        int rc = send(Show, payload, sizeof(payload), cleanup);
        if (!rc && !on && handle != frame()) visible &= ~(1u << (handle - first()));
        return rc;
    }
    int hide() {
        // Hide the parent before removing our surfaces.
        int rc = panel ? show(frame(), false, true) : 0;
        for (unsigned i = 0; i < 2 && !displaced; ++i) {
            if (!((wb() ? visible : touched) & (1u << i))) continue;
            const uint8_t target[] = {0, uint8_t(first() + i)};
            int result = wb() ? show(first() + i, false, true) : send(Erase, target, sizeof(target), true);
            if (!rc) rc = result;
        }
        return rc;
    }
    int postVectors(const wa::Picture& drawing) {
        if (!drawing.count || drawing.failed || drawing.count > wa::MaxShapes || !waWidth)
            return PostFailed;
        const uint8_t buf = visible == 1 ? 6 : 5;
        const uint8_t slot[] = {0, buf}, pen[] = {0, buf, 0};
        const uint8_t swap[] = {0, uint8_t(11 - buf), 0, buf};
        // Only the back buffer is cleared. Reusing an item ID appends
        // another polygon on CT-M-01, so send a complete changed drawing.
        int rc = 0;
        if (!panel) rc = show(buf, false);
        if (rc) return rc;
        touched |= 1u << (buf - 5);
        rc = send(Erase, slot, sizeof(slot));
        if (!rc) rc = send(Pen, pen, sizeof(pen));
        unsigned ink = 0;
        uint32_t start = now();
        for (unsigned i = 0; !rc && i < drawing.count; ++i) {
            if (now() - start > 5000) return MostStale;
            const wa::Polygon& shape = drawing.shapes[i];
            if (shape.ink != ink) {
                uint8_t color[] = {0, buf, shape.ink};
                rc = send(Color, color, sizeof(color));
                ink = shape.ink;
            }
            uint8_t data[6 + wa::MaxPoints * 4];
            unsigned n = shape.packet(data, buf, uint8_t(i), (waWidth - wa::W) / 2, waWidth == 120 ? 0 : 2);
            if (!rc) rc = send(Polygon, data, n);
        }
        if (!rc) rc = send(Swap, swap, sizeof(swap));
        if (!rc) {
            visible = 1u << (buf - 5);
            if (!panel) rc = show(frame(), true);
        }
        if (!rc) channel->posted = 1;
        return rc;
    }
    int post(const Picture& picture) {
        if (!wb() || !picture.size || picture.size > Picture::Limit) return PostFailed;
        const unsigned total = (picture.size + Picture::Part - 1) / Picture::Part;
        const uint8_t handle = first() + (visible == 1);
        uint32_t start = now();
        for (unsigned i = 0; i < total; ++i) {
            // Large 6WB pictures need more than two seconds on a busy link.
            // send() still checks ownership and fresh Park data for every part.
            if (now() - start > 5000u) return MostStale;
            const unsigned offset = i * Picture::Part;
            unsigned length = picture.size - offset;
            if (length > Picture::Part) length = Picture::Part;
            uint8_t payload[10 + Picture::Part] = {
                0, handle, 0, 0, 0, 0, 0x81, uint8_t(i + 1), uint8_t(total), 0};
            memcpy(payload + 10, picture.bytes + offset, length);
            int rc = send(Image, payload, 10 + length);
            if (rc) return rc;
        }
        int rc = 0;
        // Complete the hidden image before swapping buffers.
        unsigned old = visible;
        rc = show(handle, true);
        if (!rc && old) rc = show(first() + (old == 2), false);
        if (!rc) rc = show(frame(), true);
        const uint8_t commit[] = {0, 0, 0, frame(), 1};
        if (!rc) rc = send(Step, commit, sizeof(commit));
        if (!rc) channel->posted = 1;
        return rc;
    }
    int run(uint8_t* bgra) {
        int rc = prepare();
        if (rc || channel->selfTest) return rc;
        static Picture picture;
        static wa::Picture drawings[2];
        Frame previous = emptyFrame(diesel());
        uint32_t last = now() - 500;
        unsigned frames = 0;
        while (!(rc = poll())) {
            Frame frame;
            uint32_t time = now();
            if (time - last >= 500 && channel->read(frame, time) && (!frames || !same(previous, frame))) {
                if (frame.rpm < 0 || frame.gear != 3) return StaleChannel;
                last = time;
                unsigned commands = serial;
                if (wb()) {
                    draw(bgra, frame);
                    if (!encode32(picture, bgra, instance() != 0)) return PostFailed;
                    rc = post(picture);
                } else {
                    wa::Picture& next = drawings[frames % 2];
                    if (!wa::Dial(next, frame).render()) return PostFailed;
                    // Telemetry can change without altering a pixel of this layout.
                    if (frames && next.sameAs(drawings[(frames - 1) % 2])) {
                        previous = frame;
                        continue;
                    }
                    rc = postVectors(next);
                }
                if (rc) break;
                previous = frame;
                if (++frames == 1 || frames % 30 == 0)
                    printf("HUD_MOST frames=%u commands=%u transfer_ms=%u\n", frames, serial - commands,
                           now() - last);
            }
            usleep(10000);
        }
        return rc;
    }
    int execute(uint8_t* bgra) {
        int rc = run(bgra);
        if ((visible || touched) && !displaced && hide() && !displaced) rc = MostHidden;
        printf("HUD_MOST result=%d verified=%u posted=%u displaced=%u\n", rc, channel->linkVerified,
               channel->posted, unsigned(displaced));
        return rc;
    }
};
} // namespace mosthud
} // namespace sport
