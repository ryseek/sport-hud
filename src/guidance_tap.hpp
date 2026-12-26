#pragma once
#include "display_offer.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

namespace guidance {
// Stock NBT Manager bridge 1.21, docs/tap-bridge.md. TCP is rule zero.
// Keep observation entirely separate from the renderer and recovery policy.
struct Monitor {
    enum { Capacity = 8, MaxBatch = 64 };
    Flow flows[Capacity];
    unsigned generation, requests, local, cancels, gaps, quiet;
    unsigned budget;
    uint32_t lastReport, lastCancel;
    bool enabled, pending, uncertain;

    void log(uint32_t t, unsigned flow, const char* event, unsigned value = 0) {
        if (!budget) return;
        --budget;
        printf("HUD_B006 t=%u flow=%u event=%s value=%u\n", t, flow, event, value);
    }
    void report(uint32_t now) {
        printf("HUD_B006 t=%u enabled=%u external=%u own=%u cancels=%u gaps=%u uncertain=%u\n", now,
               unsigned(enabled), requests, local, cancels, gaps, unsigned(uncertain));
        lastReport = now;
        budget = 32;
    }
    void reset(uint32_t now, bool on) {
        *this = Monitor();
        enabled = on;
        report(now);
    }
    void invalidate(uint32_t now, unsigned id) {
        pending = false;
        uncertain = true;
        ++gaps;
        log(now, id, "incomplete");
    }
    void tick(uint32_t now, bool clear) {
        if (now - lastReport >= 30000) report(now);
        if (!pending || now - lastCancel < 1800) return;
        for (unsigned i = 0; i < Capacity; ++i)
            if (flows[i].active || (!flows[i].own && flows[i].msg.used)) return;
        pending = false;
        ++quiet;
        log(now, 0, clear && !uncertain ? "would_resume" : "hold", now - lastCancel);
    }

    void message(Flow& f, uint32_t now) {
        const Message& m = f.msg;
        if (!m.request()) return;
        if (f.own) {
            ++local;
            return;
        }
        ++requests;
        Event e = m.event();
        if (e == Ignore) {
            f.progress = 0;
            return;
        }
        if (f.cancelled(e, now)) {
            ++cancels;
            log(now, f.id, "cancel_candidate");
            pending = f.active;
            f.active = f.haveState = false;
            lastCancel = now;
            return;
        }
        // Some senders repeat the final destination clear. Neither that
        // message by itself nor a detached picture grants an idle display.
        if (!f.active && (e == Destination || e == ClearList || e == Commit || e == Detach ||
                          (e == State && (m.state == 0 || m.state == 5 || m.state == 7)))) {
            if (e == State) log(now, f.id, "state", m.state);
            if (e == Detach) log(now, f.id, "picture_detached");
            return;
        }
        pending = false;
        if (!f.active) log(now, f.id, "would_yield", m.method());
        f.active = true;
        if (e == State && (!f.haveState || f.lastState != m.state)) {
            f.lastState = m.state;
            f.haveState = true;
            log(now, f.id, "state", m.state);
        } else if (e == Attach || e == Detach) {
            log(now, f.id, e == Attach ? "picture_attached" : "picture_detached");
        } else if (e == ClearList)
            log(now, f.id, "list_cleared");
    }

    void frame(const uint8_t* bytes, size_t size, uint32_t now, unsigned ownPort) {
        Segment s;
        if (!enabled || !segment(bytes, size, s)) return;
        const bool syn = (s.flags & 2) != 0, end = (s.flags & 5) != 0;
        if (!s.size && !syn && !end) return;
        Flow* slot = 0;
        Flow* oldest = flows;
        for (unsigned i = 0; i < Capacity; ++i) {
            Flow& f = flows[i];
            if (f.source == s.source && f.port == s.port) slot = &f;
            if (!f.port || (oldest->port && now - f.last > now - oldest->last)) oldest = &f;
        }
        uint32_t seq = s.sequence + unsigned(syn);
        if (!slot || syn) {
            if (!s.size && !syn) return;
            if (!slot) slot = oldest;
            if (!slot->own && (slot->active || slot->msg.used)) invalidate(now, slot->id);
            *slot = Flow();
            slot->source = s.source;
            slot->port = s.port;
            slot->next = seq;
            slot->id = ++generation;
        }
        Flow& f = *slot;
        f.last = now;
        // The helper binds the dedicated producer alias. Record the real
        // ephemeral TCP port before its first RPC. Other ports are independent.
        if (s.source == 0xa030c778u && s.port == ownPort) f.own = true;
        if (s.size) {
            int32_t delta = int32_t(seq - f.next);
            if (delta > 0) {
                if (!f.own) invalidate(now, f.id);
                f.progress = 0;
                f.msg = Message();
                f.next = seq;
            }
            size_t skip = delta < 0 ? uint32_t(f.next - seq) : 0;
            for (size_t i = skip; i < s.size; ++i) {
                ++f.next;
                if (!f.msg.append(s.bytes[i])) {
                    if (!f.own) invalidate(now, f.id);
                    f.progress = 0;
                    f.msg = Message();
                    f.next = seq + uint32_t(s.size);
                    break;
                }
                if (f.msg.length && f.msg.used == f.msg.length) {
                    message(f, now);
                    f.msg = Message();
                }
            }
        }
        if (end) {
            if (!f.own && (f.active || f.msg.used)) invalidate(now, f.id);
            f = Flow();
        }
    }

    void receive(const uint8_t* packet, size_t n, uint32_t now, unsigned ownPort) {
        if (n < 4 || n > 2044 || packet[0] != 1 || packet[2] != 0) {
            invalidate(now, 0);
        } else if (packet[1] == 0x81 && n == 4 && packet[3] <= 1) {
            reset(now, packet[3] == 1);
        } else if (packet[1] == 0x83 && !packet[3] && n >= 18) {
            frame(packet + 4, n - 4, now, ownPort);
        } else {
            invalidate(now, 0);
        }
    }
};

// Read at most one bounded batch per controller tick. No threads, waits or
// network access. The only input is the Manager-provided datagram descriptor.
struct Tap {
    Monitor monitor;
    DisplayOffer display;
    bool listening;
    void start(const char* grant, uint32_t now) {
        int flags = grant && !strcmp(grant, "19") ? fcntl(19, F_GETFL) : -1;
        listening =
            flags >= 0 && !fcntl(19, F_SETFD, FD_CLOEXEC) && !fcntl(19, F_SETFL, flags | O_NONBLOCK);
        if (!listening)
            puts("HUD_B006 unavailable");
        else {
            printf("HUD_B006 t=%u event=waiting_for_tap\n", now);
            monitor.lastReport = now;
        }
    }
    void receive(const uint8_t* bytes, size_t n, uint32_t now, unsigned ownPort) {
        if (n >= 3 && bytes[2] == 1)
            display.receive(bytes, n, now);
        else
            monitor.receive(bytes, n, now, ownPort);
    }
    void poll(uint32_t now, unsigned ownPort, bool clear) {
        if (!listening) return;
        uint8_t bytes[2045];
        for (unsigned i = 0; i < Monitor::MaxBatch; ++i) {
            const ssize_t n = read(19, bytes, sizeof(bytes));
            if (n < 0 && errno == EINTR) return;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                monitor.tick(now, clear);
                return;
            }
            if (n <= 0) {
                listening = false;
                display = DisplayOffer();
                monitor.reset(now, false);
                return;
            }
            receive(bytes, size_t(n), now, ownPort);
        }
    }
};
} // namespace guidance
