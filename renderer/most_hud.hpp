// Display-only MOST client for the stock F-series HUD. Private to the existing
// renderer process. No direct DSI client, coding, route selection or raw network.
#pragma once
#include "channel.hpp"
#include "most_route.hpp"
#include "session.hpp"
#include "rle32.hpp"
#include "wa_dials.hpp"
#include "wa_bitmap.hpp"
#include "wb_dials.hpp"
#include <signal.h>

namespace sport {
namespace mosthud {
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
    // The bitmap and vector parents have independent visibility on 6WB.
    bool overlayPanel;
    bool waImage, waPanel, shielded;
    const Frame* committing;
    bool bitmap() const { return manualWa() && channel && channel->display.waBitmap; }
    // A data dropout changes live fields only. Loading the background again
    // should be reserved for an actual change in artwork.
    static bool samePlate(const Frame& a, const Frame& b) {
        const Settings& x = a.settings;
        const Settings& y = b.settings;
        return x.layout == y.layout && x.color == y.color && x.brightness == y.brightness &&
               x.scale.maximum == y.scale.maximum && x.scale.red == y.scale.red;
    }
    // After pacing, check the most recent coherent settings before a
    // swap or reveal. An upload can span several settings polls.
    bool current(int gear) const {
        if (gear == Missing) return true;
        if (!committing) return gear == channel->gear;
        Frame latest;
        return channel->read(latest, now()) && latest.gear == gear && samePlate(*committing, latest) &&
               (output != F30Wa || latest.settings.palette == committing->settings.palette);
    }
    uint8_t frontIcon;
    // Both instances can be registered on the same cluster. Keep one
    // consistent snapshot for the entire automatic session.
    unsigned nodes[2];
    bool automatic, registryLocked, retried, restartFrame, calibrating;
    uint32_t lastRegistry;
    // Do not retain coordinates or a destination across Manager launches.
    Destination route;
    uint32_t routeChanged, lastMeasure;
    bool remeasure;
    unsigned rechecks, swapsConfirmed;
    enum { Paused = -2, Recheck = -3, Shifted = -4 };
    bool vectorProfile() const { return output == F30Wa || output == F11Wa; }
    bool manualWa() const { return !automatic && output == F30Wa; }
    bool readyToDraw() const {
        return !channel->selfTest &&
               (channel->linkVerified ||
                (manualWa() && !bitmap() && channel->mostProfile == F30Wa && waWidth == 120));
    }
    bool wb() const { return output == WbNbt || output == WbClassic; }
    uint8_t instance() const { return output == WbNbt ? 2 : 0; }
    uint8_t frame() const { return !wb() ? 1 : instance() ? 38 : 16; }
    uint8_t first() const { return output == F11Wa ? 4 : !wb() ? 5 : instance() ? 44 : 19; }
    uint8_t icon() const { return wb() ? (instance() ? 31 : 5) : first(); }
    uint8_t iconFrame() const { return instance() ? 23 : 1; }
    // Require a coherent frame and a pair of backing images for 6WB.
    // F10/F25 advertises larger surfaces than F3x on both layouts.
    bool matchesSize(unsigned handle, unsigned w, unsigned h) {
        if (!wb()) {
            if (bitmap() && handle == 16) return waWidth == 126 && w == 250 && h == 116;
            // Match both compact guidance buffers. These sizes describe
            // the drawing area, not the cluster model or the projector.
            if (handle == first()) {
                if (!((w == 120 && h == 72) || ((w == 126 || w == 128) && h == 77))) return false;
                waWidth = w;
                return true;
            }
            return handle == first() + 1u && waWidth && w == waWidth && h == (w == 120 ? 72u : 77u);
        }
        if (handle == frame()) {
            wide = w == 286 && h == 185;
            // An explicit body constrains the measured family for both 6WB layouts.
            if (channel && channel->display.wbBody != AnyBody && wide != (channel->display.wbBody == F10))
                return false;
            return wide || (w == (instance() ? 256u : 252u) && h == 116);
        }
        if (instance() && handle == iconFrame()) return wide ? w == 292 && h == 185 : w == 250 && h == 116;
        if (handle == icon() || handle == icon() + 1u) {
            if (instance()) return wide ? w == 176 && h == 116 : w == 120 && h == 72;
            return wide ? w == 116 && h == 116 : w == 126 && h == 77;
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
        Style = 0x21c,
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
            if (!registryLocked &&
                (automatic ? nodes[0] != found[0] || nodes[1] != found[1] : node != found[instance() == 2]))
                lastRegistry = now();
            if (automatic) {
                if (registryLocked && (nodes[0] != found[0] || nodes[1] != found[1])) return MostLost;
                nodes[0] = found[0];
                nodes[1] = found[1];
            } else {
                unsigned current = found[instance() == 2];
                if ((registryLocked || serial) && current != node) return MostLost;
                node = current;
            }
        } else if (b[1] == 4) {
            if (n != 12) return MostLost;
            if (q && le32(b + 4) == serial) {
                if (b[8]) {
                    printf("HUD_MOST host=refused method=%x status=%u\n", q->method, b[8]);
                    return MostRejected;
                }
                q->sent = true;
            }
        } else if (b[1] == 3) {
            if (n < 24 || n != 24 + int(le16(b + 20)) || le16(b + 22) || le32(b + 16)) return MostLost;
            unsigned src = le16(b + 4), dst = le16(b + 6), method = le16(b + 10);
            if (routeNotice(b) && src && src != self && src == (automatic ? nodes[0] : node) &&
                (output == Auto || vectorProfile())) {
                Destination next = destination(b + 24, n - 24);
                if (next != route) {
                    route = next;
                    routeChanged = now();
                    if (registryLocked && (channel->mostProfile || channel->routeWait)) remeasure = true;
                    printf("HUD_MOST route=%s changed=1\n", destinationName(route));
                }
                return 0;
            }
            if (b[8] != 0x82 || (b[9] != 0 && b[9] != 2)) return 0;
            if (b[3] <= 8 && b[3] != 1 && src != self && method != Size &&
                (method >= 0x200 && method <= 0xc09)) {
                // In Auto both instances are candidates until the last size
                // reply. Do not ignore broadcasts or an unknown destination.
                bool selected = !automatic || channel->linkVerified;
                unsigned target = selected ? node : nodes[b[9] == 2];
                if ((selected && b[9] != instance()) ||
                    (target && dst >= 256 && dst < 0x5000 && dst != target))
                    return 0;
                bool released = !serial && method == Show && n == 27 && b[26] == 0;
                printf("HUD_MOST foreign instance=%u method=%x action=%s\n", b[9], method,
                       released ? "wait" : "yield");
                if (!released) return MostBusy;
                lastRegistry = now();
                return 0;
            }
            if (b[9] != instance() || src != node || dst != self) return 0;
            if (method == Swap && vectorProfile() && b[3] == 13 && n == 28 &&
                ((be16(b + 24) == first() && be16(b + 26) == first() + 1u) ||
                 (be16(b + 26) == first() && be16(b + 24) == first() + 1u))) {
                if (++swapsConfirmed == 1)
                    printf("HUD_MOST first_swap_ack=%u->%u\n", be16(b + 24), be16(b + 26));
            }
            // Only complete silence allows the fixed F30 layout. A malformed,
            // out-of-order or late size response is evidence against silence.
            if (vectorProfile() && registryLocked && method == Size &&
                (!automatic || channel->linkVerified || channel->routeWait)) {
                if (b[3] == 15 || b[3] == 9) return SizeRefused;
                if (!q || q->method != Size || b[3] != 13 || n < 26 || be16(b + 24) != q->handle)
                    return MostRejected;
            }
            // A terminal refusal for a vector call can arrive after the host
            // already returned its send result. Stop before the next swap.
            if ((b[3] == 15 || b[3] == 9) &&
                (method == Swap || method == Pen || method == Color || method == Polygon ||
                 method == Erase || method == Show || method == Style || method == Step))
                return MostRejected;
            if (!q || method != q->method) return 0;
            if (b[3] == 15 || b[3] == 9) {
                printf("HUD_MOST terminal=refused method=%x op=%u\n", method, b[3]);
                return method == Size ? SizeRefused : MostRejected;
            }
            if (b[3] != 13 || n < 26 || be16(b + 24) != q->handle) return 0;
            if (method == Size) {
                if (n != 30 && (n != 31 || b[26] != 1)) return MostRejected;
                unsigned w = be16(b + n - 4), h = be16(b + n - 2);
                printf("HUD_MOST size instance=%u handle=%u width=%u height=%u\n", instance(), q->handle, w,
                       h);
                if (!probe && vectorProfile() && q->handle == first() && w == 176 && h == 126)
                    return ClusterRoute;
                if (probe) {
                    if (q->answered && !probe->is(w, h)) return UnsupportedSink;
                    probe->width = w;
                    probe->height = h;
                } else if (!matchesSize(q->handle, w, h))
                    return !w && !h ? NoSurface : UnsupportedSink;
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
        if (relinquishOnly(channel->intervention) || (cleanup && relinquishOnly(channel->mostPause))) {
            displaced = true;
            return MostBusy;
        }
        // Drain the pending RESULT before switching. Never send even cleanup
        // commands into a newly routed display or another producer's picture.
        if (!q && remeasure && vectorProfile()) {
            if (cleanup) displaced = true;
            return Recheck;
        }
        if (!cleanup) {
            // A live Clear may need the back buffer to cover the
            // display. Finish an already issued swap before picking
            // that buffer, or fall back to hiding on a lost result.
            if (channel->liveClear && q && q->method == Swap) return 0;
            if (*interrupted || channel->stopRequested || channel->intervention ||
                (parent > 0 && getppid() != parent))
                return Cancelled;
            uint32_t stamp = channel->published;
            if (now() - stamp > 1000 || !mostGearAllowed(channel->gear, channel->selfTest))
                return StaleChannel;
            // Withdraw a live or partially drawn chart without waiting for
            // the next gauge refresh. Finish any outstanding request first.
            const bool paused =
                channel->mostPause != Clear || (calibrating && (!channel->palette || channel->gear != 3));
            if (paused && readyToDraw()) restartFrame = true;
            // Drain the pending RESULT/ACK before abandoning this frame.
            if (!q && (paused || restartFrame)) return Paused;
        }
        return 0;
    }

    int send(unsigned method, const uint8_t* payload, unsigned length, bool cleanup = false,
             int expectedGear = Missing) {
        if (method != Size && !readyToDraw()) return TestInterrupted;
        if (length > Picture::Part + 10 || length < 2 || !self || !node || displaced) return MostLost;
        while (now() - lastSend < (wb() ? 13u : 12u)) usleep(1000);
        int rc = poll(0, cleanup);
        while (rc == Paused && method == Size) {
            usleep(10000);
            rc = poll();
        }
        if (rc) return rc;
        // After pacing and ownership checks, leave a superseded drawing
        // in the hidden buffer. The next frame will clear it before use.
        if (!current(expectedGear)) return Shifted;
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
        if (method == Erase && !cleanup && (payload[1] == icon() || payload[1] == icon() + 1))
            touched |= 1u << (payload[1] - icon());
        if (method == Show && payload[2]) {
            if (bitmap() && payload[1] == 16) {
                waPanel = true;
                channel->hybridPosted = Channel::HybridUnknown;
            } else if (bitmap() && payload[1] == 19)
                waImage = true;
            else if (payload[1] == frame())
                panel = true;
            else if (wb() && payload[1] == iconFrame())
                overlayPanel = true;
            else if (payload[1] == first() || payload[1] == first() + 1)
                visible |= 1u << (payload[1] - first());
        }
        lastSend = now();
        Request request = {method, be16(payload), method == Image ? unsigned(payload[7]) : 0u, false,
                           method != Size && method != Image};
        while (now() - lastSend < (cleanup ? 250u : method == Size ? (wb() ? 3000u : 8000u) : 800u)) {
            rc = poll(&request, cleanup);
            if (rc || (request.sent && request.answered)) break;
            usleep(4000);
        }
        if (!rc && (!request.sent || !request.answered))
            rc = method == Size && request.sent ? NoSize : MostStale;
        if (method == Size || rc)
            printf("HUD_MOST method=%x instance=%u handle=%u elapsed_ms=%u host_ok=%u terminal_ok=%u "
                   "code=%d\n",
                   method, instance(), request.handle, now() - lastSend, unsigned(request.sent),
                   unsigned((method == Size || method == Image) && request.answered), rc);
        return rc;
    }
    int size(uint8_t handle, Dimensions* raw = 0) {
        const uint8_t payload[] = {0, handle};
        probe = raw;
        int rc = send(Size, payload, sizeof(payload));
        // A single extra read per session, only after the bridge accepted
        // the first request. Never replay a refusal or a display command.
        if (rc == NoSize && !retried) {
            retried = true;
            printf("HUD_MOST retry=size instance=%u handle=%u\n", instance(), handle);
            rc = send(Size, payload, sizeof(payload));
        }
        probe = 0;
        return rc;
    }
    // NoSize is returned only after a successful host dispatch and a
    // terminal timeout. A partial pair, refusal or lost link is never enough.
    int checkManualWa() {
        // The vector-only fallback cannot establish bitmap alignment.
        if (bitmap()) return verifySizes();
        int left = size(5);
        if (left != NoSize) return left ? left : size(6);
        Dimensions right = {};
        int rc = size(6, &right);
        if (rc == NoSize) return WaUnverified;
        if (rc) return rc;
        return right.is(0, 0) ? NoSurface : NoSize;
    }
    int verifySizes() {
        int rc = wb() ? size(frame()) : 0;
        if (!rc) rc = size(first());
        if (!rc) rc = size(first() + 1);
        if (!rc && bitmap()) rc = waWidth == 126 ? size(16) : UnsupportedSink;
        return rc;
    }
    int identify() {
        if ((nodes[0] && nodes[1] && nodes[0] != nodes[1]) || nodes[0] == self || nodes[1] == self)
            return ChooseTransport;
        // Inspect both advertised terminals before committing. A positive
        // zero-size answer means an absent surface. Silence proves nothing.
        Dimensions nbt = {}, icon = {};
        int rc, firstError = 0;
        if (nodes[1]) {
            output = WbNbt;
            node = nodes[1];
            firstError = size(frame(), &nbt);
            if (firstError && firstError != NoSize && firstError != SizeRefused) return firstError;
        }
        if (nodes[0]) {
            output = F30Wa;
            node = nodes[0];
            rc = size(5, &icon);
            if (rc) return rc;
        }
        if (firstError) return firstError;
        if (!nbt.is(0, 0)) {
            if (!icon.is(0, 0)) return ChooseTransport;
            output = WbNbt;
            node = nodes[1];
            if (!matchesSize(frame(), nbt.width, nbt.height)) return UnsupportedSink;
            rc = size(first());
            return rc ? rc : size(first() + 1);
        }
        if (!nodes[0] || icon.is(0, 0)) return NoSurface;
        Dimensions second = {};
        rc = size(6, &second);
        if (rc) return rc;
        if (!second.is(icon.width, icon.height)) return UnsupportedSink;
        if (icon.is(176, 126)) return ClusterRoute;
        if (icon.is(120, 72) || icon.is(128, 77)) {
            waWidth = icon.width;
            return 0;
        }
        // 126x77 is shared by F30 HUD and 6WB Classic. Both use the same
        // compact vector pair. Only a verified bitmap parent AND both images
        // may upgrade this to a layered display. Never infer a pair from silence.
        if (!icon.is(126, 77) && !icon.is(116, 116)) return ChooseTransport;
        output = WbClassic;
        rc = size(frame());
        if (icon.is(126, 77) && (rc == NoSurface || rc == NoSize)) {
            printf("HUD_MOST compact=126x77 optional_parent=%d vectors_only=1\n", rc);
            output = F30Wa;
            waWidth = 126;
            return 0;
        }
        if (rc) return rc;
        if (wide != icon.is(116, 116)) return UnsupportedSink;
        rc = size(first());
        return rc ? rc : size(first() + 1);
    }
    int prepare() {
        const int flags = fcntl(fd, F_GETFL);
        if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK)) return NoMost;
        automatic = output == Auto;
        uint32_t began = lastRegistry = now();
        bool ready = false;
        do {
            int rc = poll();
            if (rc && rc != Paused) return rc;
            if (!rc && self && (automatic ? nodes[0] || nodes[1] : node && self != node) &&
                now() - lastRegistry >= 250) {
                ready = true;
                break;
            }
            usleep(10000);
        } while (now() - began < 10000);
        printf("HUD_MOST registry_ms=%u ready=%d instance0=%d instance2=%d\n", now() - began, int(ready),
               int(automatic ? nodes[0] != 0 : node && !instance()),
               int(automatic ? nodes[1] != 0 : node && instance() == 2));
        if (!ready) return NoTerminal;
        registryLocked = true;
        int rc = automatic ? identify() : manualWa() ? checkManualWa() : verifySizes();
        // Classic Auto already checked 5/6 and their correspondence to
        // the bitmap frame. Its top-level panel 1 has no size response.
        if (!rc && wb() && (instance() || !automatic)) {
            if (instance()) rc = size(iconFrame());
            if (!rc) rc = size(icon());
            if (!rc) rc = size(icon() + 1);
        }
        const bool fixed = rc == WaUnverified;
        if (!rc || fixed) {
            do {
                rc = poll();
                if (rc == Paused) usleep(10000);
            } while (rc == Paused);
        }
        // The destination may have changed during the last size request.
        if (!rc && vectorProfile()) {
            if (route == Instruments) return ClusterRoute;
            if (route == Other) return RouteUnclear;
        }
        if (automatic && rc) {
            printf("HUD_MOST auto=unresolved code=%d reason=%s\n", rc, resultLabel(rc));
        }
        if (!rc) {
            printf("HUD_MOST selection=%s profile=%s\n", automatic ? "auto" : "manual",
                   transportName(output));
            if (manualWa())
                printf("HUD_MOST f30-6wa rendering=%s fit=%s\n", bitmap() ? "hybrid" : "vector",
                       channel->display.waNative ? "native" : "glass");
            if (fixed) {
                puts("HUD_MOST fixed=120x72 measured=0 reason=both-buffers-silent");
                if (channel->selfTest) return WaUnverified;
                waWidth = 120;
            }
            channel->mostProfile = output;
            barrier();
            channel->linkVerified = !fixed;
        }
        return rc;
    }
    int show(uint8_t handle, bool on, bool cleanup = false, int expectedGear = Missing) {
        const uint8_t payload[] = {0, handle, uint8_t(on)};
        int rc = send(Show, payload, sizeof(payload), cleanup, expectedGear);
        if (!rc && !on) {
            if (bitmap() && handle == 16)
                waPanel = false;
            else if (bitmap() && handle == 19)
                waImage = false;
            else if (handle == frame())
                panel = false;
            else if (wb() && handle == iconFrame())
                overlayPanel = false;
            else if (handle == first() || handle == first() + 1)
                visible &= ~(1u << (handle - first()));
        }
        return rc;
    }
    int hideOverlay(bool cleanup) {
        int rc = overlayPanel ? show(iconFrame(), false, cleanup) : 0;
        if (rc && !cleanup) return rc;
        for (unsigned i = 0; i < 2 && !displaced; ++i) {
            if (!(touched & (1u << i))) continue;
            uint8_t slot[] = {0, uint8_t(icon() + i)};
            int result = show(slot[1], false, cleanup);
            if (!result) result = send(Erase, slot, sizeof(slot), cleanup);
            if (!rc) rc = result;
            if (rc && !cleanup) break;
        }
        if (!rc) {
            touched = 0;
            frontIcon = 0;
        }
        return rc;
    }
    int hideBitmap(bool cleanup) {
        int rc = waPanel ? show(16, false, cleanup) : 0;
        // The parent and child are independent. If the parent's host
        // reply times out, still try the child we showed in this session.
        // Never send into another producer's display after displacement.
        if (waImage && (!rc || (cleanup && rc == MostStale && !displaced))) {
            int child = show(19, false, cleanup);
            if (!rc) rc = child;
        }
        return rc;
    }
    int hide() {
        // Withdraw the colour plate before removing the mask over the lit lamps.
        int rc = wb() ? 0 : hideBitmap(true);
        if (panel && !displaced) {
            int result = show(frame(), false, true);
            if (!rc) rc = result;
        }
        if (wb() && !displaced) {
            int result = hideOverlay(true);
            if (!rc) rc = result;
        }
        for (unsigned i = 0; i < 2 && !displaced; ++i) {
            if (!((wb() ? visible : touched) & (1u << i))) continue;
            const uint8_t target[] = {0, uint8_t(first() + i)};
            int result = wb() ? show(first() + i, false, true) : send(Erase, target, sizeof(target), true);
            if (!rc) rc = result;
        }
        return rc;
    }
    int discardFrame() {
        calibrating = shielded = false;
        channel->mostShown = 0;
        // A 6WB interruption between the two visibility commands can
        // leave both buffers visible. Defer the reset until ownership is
        // confirmed and keep the redraw pending even if inputs are unchanged.
        restartFrame = relinquishOnly(channel->mostPause);
        if (restartFrame || !(visible || touched || panel || waImage || waPanel)) return 0;
        if (hide()) return displaced ? MostBusy : MostHidden;
        panel = false;
        visible = touched = 0;
        return 0;
    }
    int polygons(const wa::Picture& drawing, uint8_t buf, int dx, int dy, int width, bool cleanup = false) {
        unsigned ink = 0;
        int rc = 0;
        uint32_t start = now();
        for (unsigned i = 0; !rc && i < drawing.count; ++i) {
            if (now() - start > 5000) return MostStale;
            const wa::Polygon& shape = drawing.shapes[i];
            if (shape.ink != ink) {
                uint8_t color[] = {0, buf, shape.ink};
                rc = send(Color, color, sizeof(color), cleanup);
                ink = shape.ink;
            }
            uint8_t data[6 + wa::MaxPoints * 4];
            unsigned n = shape.packet(data, buf, uint8_t(i), dx, dy, width);
            if (!rc) rc = send(Polygon, data, n, cleanup);
        }
        return rc;
    }
    int step(uint8_t parent) {
        const uint8_t commit[] = {0, 0, 0, parent, 1};
        return send(Step, commit, sizeof(commit));
    }
    int postOverlay(const wa::Picture& drawing, int gear, uint8_t staged = 0) {
        if (!wb() || drawing.failed || drawing.count > wa::MaxShapes) return PostFailed;
        uint8_t buf = icon() + (frontIcon == icon());
        bool init = !(touched & (1u << (buf - icon())));
        const uint8_t slot[] = {0, buf}, pen[] = {0, buf, 1}, style[] = {0, buf, 3};
        // Start with both icons hidden. Never show a leftover icon on top of
        // a new background, including while the first overlay is assembled.
        int rc = frontIcon ? 0 : show(icon() + 1, false);
        if (!rc && !frontIcon) rc = show(buf, false);
        if (!rc) rc = send(Erase, slot, sizeof(slot));
        if (!rc && init) rc = send(Pen, pen, sizeof(pen));
        if (!rc && init) rc = send(Style, style, sizeof(style));
        if (!rc)
            rc = polygons(drawing, buf, wide ? (instance() ? 28 : -2) : 0, wide ? 20 : 0,
                          wide ? (instance() ? 176 : 116) : 120);
        if (!rc && frontIcon) {
            const uint8_t swap[] = {0, frontIcon, 0, buf};
            rc = send(Swap, swap, sizeof(swap), false, gear);
        } else if (!rc) {
            rc = show(iconFrame(), true);
            if (!rc) rc = show(buf, true, false, gear);
            if (!rc) rc = step(iconFrame());
        }
        // An unmasked colour plate would briefly light every RPM segment.
        if (!rc && staged) rc = present(staged, gear);
        if (!rc) {
            frontIcon = buf;
            channel->posted = 1;
        }
        return rc;
    }
    // The F30 126 x 77 drawing already uses buffer coordinates. Other
    // vector profiles keep their original centred 120 x 72 artwork.
    bool native126() const { return output == F30Wa && waWidth == wa::Dial126::Width; }
    bool drawDials(wa::Picture& next, const Frame& frame) {
        calibrating = frame.settings.palette && frame.gear == 3 && output == F30Wa &&
                      channel->linkVerified && !channel->selfTest;
        if (calibrating) {
            wa::Dial126::calibration(next, native126() && !channel->display.waNative);
            return !next.failed;
        }
        if (wb()) return wb::Overlay(next, frame).render();
        if (bitmap()) {
            wa::ColourDial(next, frame, channel->display.waNative).live();
            return !next.failed;
        }
        if (native126()) return wa::Dial126(next, frame).render(!channel || !channel->display.waNative);
        return wa::Dial(next, frame).render();
    }
    int postVectors(const wa::Picture& drawing, int gear, bool shield = false, bool cleanup = false) {
        if (!drawing.count || drawing.failed || drawing.count > wa::MaxShapes || !waWidth)
            return PostFailed;
        const uint8_t buf = first() + (visible == 1);
        const uint8_t slot[] = {0, buf}, pen[] = {0, buf, 0};
        const uint8_t swap[] = {0, uint8_t(first() + (buf == first())), 0, buf};
        // Only the back buffer is cleared. Reusing an item ID appends
        // another polygon on CT-M-01, so send a complete changed drawing.
        int rc = 0;
        bool init = !(touched & (1u << (buf - first())));
        if (cleanup && (!shield || init || !panel || !bitmap())) return MostHidden;
        if (!panel) rc = show(buf, false);
        if (rc) return rc;
        rc = send(Erase, slot, sizeof(slot), cleanup);
        if (!rc && (init || !bitmap())) rc = send(Pen, pen, sizeof(pen));
        if (!rc && init && bitmap()) {
            const uint8_t style[] = {0, buf, 3};
            rc = send(Style, style, sizeof(style));
        }
        const int dx = native126() ? 0 : (waWidth - wa::W) / 2;
        const int dy = native126() || waWidth == 120 ? 0 : 2;
        if (!rc) rc = polygons(drawing, buf, dx, dy, waWidth, cleanup);
        // A black foreground stays in sight until the replacement plate
        // is ready. One final icon swap reveals both layers.
        if (!rc && bitmap() && !shield && !calibrating) {
            if (!waImage) rc = show(19, true, false, gear);
            if (!rc && !waPanel) rc = show(16, true, false, gear);
        }
        if (!rc) rc = send(Swap, swap, sizeof(swap), cleanup, gear);
        if (!rc) {
            visible = 1u << (buf - first());
            if (!panel) rc = show(frame(), true, false, gear);
        }
        if (!rc) {
            shielded = shield;
            if (!shield) {
                if (bitmap() && !calibrating) channel->hybridPosted = Channel::HybridDisplayed;
                channel->posted = 1;
                channel->routeWait = 0;
            }
        }
        return rc;
    }
    int shieldPlate(bool cleanup = false) {
        if (shielded) return 0;
        static wa::Picture p;
        p.count = 0;
        p.failed = false;
        const Frame f = emptyFrame(diesel());
        wa::ColourDial dial(p, f, channel->display.waNative);
        dial.box(dial.cover(), 0, 0, dial.Width, dial.Height);
        int rc = postVectors(p, Missing, true, cleanup);
        if (!rc) channel->mostShown = 0;
        return rc;
    }
    int upload(const Picture& picture, uint8_t handle) {
        if (!picture.size || picture.size > Picture::Limit) return PostFailed;
        const unsigned total = (picture.size + Picture::Part - 1) / Picture::Part;
        uint32_t start = now();
        for (unsigned i = 0; i < total; ++i) {
            // Large 6WB pictures need more than two seconds on a busy link.
            // send() still checks ownership and fresh gear data for every part.
            if (now() - start > 5000u) return MostStale;
            const unsigned offset = i * Picture::Part;
            unsigned length = picture.size - offset;
            if (length > Picture::Part) length = Picture::Part;
            uint8_t payload[10 + Picture::Part] = {
                0, handle, 0, 0, 0, 0, 0x81, uint8_t(i + 1), uint8_t(total), 0};
            if (bitmap()) {
                payload[3] = wa::ColourDial::originX(channel->display.waNative);
                payload[5] = wa::ColourDial::originY(channel->display.waNative);
                payload[6] = 0x83;
            }
            memcpy(payload + 10, picture.bytes + offset, length);
            int rc = send(Image, payload, 10 + length);
            if (rc) return rc;
        }
        return 0;
    }
    int present(uint8_t handle, int gear) {
        if (!wb() || (handle != first() && handle != first() + 1)) return PostFailed;
        unsigned old = visible;
        int rc = show(handle, true, false, gear);
        if (!rc && old) rc = show(first() + (old == 2), false);
        if (!rc) rc = show(frame(), true, false, gear);
        if (!rc) rc = step(frame());
        return rc;
    }
    // Reuse the original MOST session. During a route transition there is
    // no safe surface to clear. Require a fresh measured pair on the way back,
    // even when a manual session originally used the fixed-size fallback.
    int refreshRoute(int reason) {
        if (channel->selfTest) return reason == Recheck ? TestInterrupted : reason;
        // A new route invalidates the old ownership record. A size
        // reply or a calibration chart cannot certify the old plate.
        if (channel->hybridPosted) channel->hybridPosted = Channel::HybridUnknown;
        calibrating = false;
        panel = waPanel = waImage = shielded = false;
        channel->mostShown = 0;
        visible = touched = waWidth = 0;
        channel->linkVerified = channel->posted = 0;
        channel->routeWait = 1;
        if (reason == ClusterRoute && !remeasure) route = Instruments;
        printf("HUD_MOST waiting_for_route=%s\n", destinationName(route));
        for (;;) {
            remeasure = false;
            restartFrame = false;
            int rc = poll();
            if (rc == Recheck) continue;
            if (rc && rc != Paused) return rc;
            if (route == Other) return RouteUnclear;
            if (rc == Paused || route != Windshield || now() - routeChanged < 500 ||
                (rechecks && now() - lastMeasure < 2000)) {
                usleep(20000);
                continue;
            }
            lastMeasure = now();
            ++rechecks;
            channel->routeWait = 2;
            rc = verifySizes();
            if (rc == Recheck || remeasure) {
                if (rc && rc != Recheck && rc != ClusterRoute) return rc;
                channel->routeWait = 1;
                continue;
            }
            if (rc) return rc;
            channel->mostProfile = output;
            barrier();
            channel->linkVerified = 1;
            // Keep the recheck status until a complete new frame has been sent.
            printf("HUD_MOST route=verified width=%u rechecks=%u\n", waWidth, rechecks);
            return 0;
        }
    }
    int run(uint8_t* bgra) {
        int rc = prepare();
        if (vectorProfile() && (rc == ClusterRoute || rc == Recheck)) rc = refreshRoute(rc);
        if (rc || channel->selfTest) return rc;
        static Picture picture;
        static wa::Picture drawings[2];
        Frame previous = emptyFrame(diesel());
        Frame backdrop = previous;
        uint32_t last = now() - 500;
        unsigned frames = 0;
        for (;;) {
            rc = poll();
            if (rc == Recheck) {
                rc = refreshRoute(rc);
                if (rc) return rc;
                frames = 0;
                last = now() - 500;
                continue;
            }
            if (rc == Paused) {
                rc = discardFrame();
                if (rc) return rc;
                frames = 0;
                last = now() - 500;
                usleep(10000);
                continue;
            }
            if (rc) break;
            Frame frame;
            uint32_t time = now();
            if (time - last >= (wb()       ? 40u
                                : bitmap() ? 84u
                                           : 500u) &&
                channel->read(frame, time) && (!frames || (wb() && !frontIcon) || !same(previous, frame))) {
                if (frame.rpm < 0 || !mostGearAllowed(frame.gear, false)) return StaleChannel;
                last = time;
                unsigned commands = serial;
                uint8_t staged = 0;
                bool background = wb() && (!panel || !visible || !wb::sameBackground(backdrop, frame));
                if (background) {
                    // Only the stationary artwork goes through the slow bitmap path.
                    Frame base = frame;
                    base.rpm = Missing;
                    draw(bgra, base, true);
                    if (!encode32(picture, bgra, instance() != 0, wide)) return PostFailed;
                    staged = first() + (visible == 1);
                    rc = upload(picture, staged);
                    if (!rc) channel->mostShown = 0;
                    if (!rc && panel) rc = show(this->frame(), false);
                    if (!rc) rc = hideOverlay(false);
                    if (rc == Paused) continue;
                    if (rc) break;
                    backdrop = frame;
                    // Telemetry may have changed during upload. Never combine
                    // a new layout with an old background.
                    Frame fresh;
                    if (!channel->read(fresh, now()) || !wb::sameBackground(frame, fresh)) {
                        frames = 0;
                        continue;
                    }
                    frame = fresh;
                }
                if (bitmap()) {
                    bool chart = frame.settings.palette && frame.gear == 3;
                    if (chart != calibrating || (!chart && (!waPanel || !samePlate(backdrop, frame)))) {
                        // Only one bitmap slot is known on 6WA. Cover
                        // it before withdrawing the previous artwork.
                        rc = shieldPlate();
                        if (!rc) rc = hideBitmap(false);
                        if (!rc && !chart) {
                            if (!wa::ColourDial(drawings[0], frame).encode(picture)) return PostFailed;
                            // Stage the plate invisibly even on the first frame.
                            rc = show(19, false);
                            if (!rc) rc = upload(picture, 19);
                        }
                        if (rc == Paused || rc == Recheck) continue;
                        if (rc) break;
                        backdrop = frame;
                        frames = 0;
                        Frame fresh;
                        if (!channel->read(fresh, now()) || !samePlate(frame, fresh) ||
                            chart != (fresh.settings.palette && fresh.gear == 3))
                            continue;
                        frame = fresh;
                    }
                }
                // A background or chart change resets the comparison pair. Pick
                // the slot after that reset so the next update sees the actual
                // last drawing, even when the previous frame count was odd.
                wa::Picture& next = drawings[frames % 2];
                if (!drawDials(next, frame)) return PostFailed;
                if ((!wb() || frontIcon) && frames && next.sameAs(drawings[(frames - 1) % 2])) {
                    previous = frame;
                    continue;
                }
                committing = &frame;
                rc = wb() ? postOverlay(next, frame.gear, staged) : postVectors(next, frame.gear);
                committing = 0;
                if (rc == Shifted) {
                    last = now() - 500;
                    continue;
                }
                if (rc == Paused || rc == Recheck) continue;
                if (rc) break;
                channel->mostShown = Channel::presentation(frame, calibrating);
                previous = frame;
                if (++frames == 1 || frames % 30 == 0)
                    printf("HUD_MOST frames=%u commands=%u transfer_ms=%u\n", frames, serial - commands,
                           now() - last);
            }
            usleep(wb() ? 2000 : 10000);
        }
        return rc;
    }
    int execute(uint8_t* bgra) {
        int rc = run(bgra);
        if (rc != MostHidden && (visible || touched || panel || waImage || waPanel) && !displaced) {
            // While Manager still services the bridge, hide the two
            // layers together. Direct Stop gets the shortest teardown.
            int cover = 0;
            if (channel->liveClear && rc == Cancelled && waPanel && panel && !shielded)
                cover = shieldPlate(true);
            // Preserve a takeover during either operation. A failed
            // cover alone must never suppress the mandatory hides.
            const int cleanup = displaced ? cover : hide();
            if (cleanup == MostBusy || cleanup == MostLost)
                rc = cleanup;
            else if (cleanup)
                rc = MostHidden;
        }
        if (vectorProfile()) printf("HUD_MOST swap_acks=%u rechecks=%u\n", swapsConfirmed, rechecks);
        printf("HUD_MOST result=%d verified=%u posted=%u displaced=%u\n", rc, channel->linkVerified,
               channel->posted, unsigned(displaced));
        return rc;
    }
};
} // namespace mosthud
} // namespace sport
