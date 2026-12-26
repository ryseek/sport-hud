// Synthetic Manager v1 Tap datagrams. No live sockets, firmware or route data.
#include "guidance_tap.hpp"
#include <assert.h>
#include <vector>

namespace {
using namespace guidance;
typedef std::vector<uint8_t> Bytes;
void put(Bytes& b, size_t i, uint32_t v, unsigned n = 4) {
    while (n) {
        b[i + --n] = uint8_t(v);
        v >>= 8;
    }
}
Bytes model(unsigned method, unsigned type, unsigned bytes, unsigned value = 0, unsigned handle = 200) {
    Bytes b(16 + bytes);
    put(b, 0, 0xb0060000u | method);
    put(b, 4, bytes + 8);
    b[12] = b[13] = 1;
    put(b, 16, handle);
    if (type) {
        put(b, 20, type << 24);
        put(b, 33, type << 24);
        b[24] = b[37] = type;
        put(b, 25, bytes - 17);
        put(b, 29, type == 33 ? 2 : type == 7 ? 6 : 1);
    }
    if (type == 33) b[46] = value;
    if (type == 7) put(b, 51, value);
    return b;
}
Bytes stop(unsigned handle = 200) {
    Bytes stream;
    for (const Bytes& b : {model(9, 33, 59, 7), model(9, 33, 59, 5), model(9, 33, 59, 0, handle),
                           model(12, 32, 42), model(4, 0, 4), model(9, 17, 75)})
        stream.insert(stream.end(), b.begin(), b.end());
    return stream;
}
struct Sender {
    Monitor& receiver;
    uint32_t seq;
    unsigned port;
    Sender(Monitor& m, unsigned p = 1234) : receiver(m), seq(0xffffff80u), port(p) {}
    Bytes wire(const Bytes& data, bool vlan = false) {
        size_t ip = 4 + (vlan ? 18 : 14), tcp = ip + 20;
        Bytes b(tcp + 20);
        b[0] = 1;
        b[1] = 0x83;
        if (vlan) put(b, 16, 0x81000049);
        put(b, ip - 2, 0x0800, 2);
        b[ip] = 0x45;
        put(b, ip + 2, 40 + data.size(), 2);
        b[ip + 9] = 6;
        put(b, ip + 12, 0xa030c778u);
        put(b, ip + 16, 0xa030c760u);
        put(b, tcp, port, 2);
        put(b, tcp + 2, 30502, 2);
        put(b, tcp + 4, seq);
        b[tcp + 12] = 0x50;
        b[tcp + 13] = 0x18;
        b.insert(b.end(), data.begin(), data.end());
        return b;
    }
    void send(const Bytes& data, unsigned t, bool tagged = false) {
        Bytes b = wire(data, tagged);
        receiver.receive(b.data(), b.size(), t, 4321);
        seq += data.size();
    }
};
void splitAndReplay() {
    const Bytes cancel = stop();
    for (size_t split = 1; split < cancel.size(); ++split) {
        Monitor m = {};
        m.enabled = true;
        Sender other(m), own(m, 4321);
        own.send(cancel, 0);
        other.send(model(9, 33, 59, 2), 1, true);
        Bytes first(cancel.begin(), cancel.begin() + split);
        other.send(first, 10);
        other.seq -= split;
        other.send(first, 10, true); // retransmission before a split header or body
        other.send(Bytes(cancel.begin() + split, cancel.end()), 11);
        assert(m.local == 6 && m.requests == 7 && m.cancels == 1 && !m.gaps && m.pending);
        m.tick(1810, true);
        assert(!m.quiet);
        m.tick(1811, true);
        assert(m.quiet == 1);
    }
}
void uncertain() {
    Monitor m = {};
    m.reset(0, true);
    Sender a(m), b(m, 1235);
    a.send(model(9, 33, 59, 2), 0);
    a.send(model(11, 7, 71, 0xffffffffu), 20);
    a.send(model(9, 33, 59, 7), 30);
    a.send(model(9, 33, 59, 0), 40);
    a.send(stop(201), 60);
    m.tick(9000, true);
    assert(!m.cancels && !m.quiet);
    b.send(model(9, 33, 59, 1), 9100);
    a.send(stop(), 9500);
    m.tick(12000, true);
    assert(m.cancels == 1 && !m.quiet); // second producer still active
    b.send(stop(), 12100);
    b.send(model(9, 33, 59, 2), 12500);
    m.tick(15000, true);
    assert(!m.quiet && !m.pending);
    Bytes end = stop();
    b.send(Bytes(end.begin(), end.begin() + 150), 15100);
    ++b.seq; // loss between states 5 and 0
    b.send(Bytes(end.begin() + 150, end.end()), 15200);
    assert(m.gaps && m.uncertain && m.cancels == 2 && !m.pending);
    b.send(Bytes{1}, 15300);
    Bytes closed = b.wire({});
    closed[51] = 1;
    m.receive(closed.data(), closed.size(), 15301, 0);
    assert(m.cancels == 2 && m.gaps >= 2);
}
void validate() {
    Monitor m = {};
    Sender s(m);
    const uint8_t off[] = {1, 0x81, 0, 0}, on[] = {1, 0x81, 0, 1};
    m.receive(off, 4, 0, 0);
    s.send(stop(), 1);
    assert(!m.enabled && !m.requests);
    m.receive(on, 4, 5, 0);
    Bytes b = s.wire(stop());
    Segment parsed;
    for (size_t n = 0; n < b.size() - 4; ++n) assert(!segment(b.data() + 4, n, parsed));
    for (unsigned at : {0, 1, 2, 3, 16, 18, 24, 27, 34, 40, 50}) {
        Bytes bad = b;
        bad[at] = 0xff;
        m.receive(bad.data(), bad.size(), 10, 0);
    }
    assert(!m.requests && !m.cancels);
    Bytes list = model(9, 33, 59, 7);
    list[1] = 0x0e; // RIC List shares the port
    s.send(list, 20);
    assert(!m.requests);
    Bytes malformed = stop();
    put(malformed, 4, 0xffffffffu);
    s.send(malformed, 30);
    assert(m.gaps && !m.cancels);
    m.receive(off, 4, 50, 0);
    assert(!m.enabled && !m.pending);
}
Bytes announcement() {
    // One B009 offer, one IPv4 endpoint, as a stock Manager UDP tap record.
    Bytes w(66);
    put(w, 0, 0x01820100);
    put(w, 4, 0xa030c760);
    put(w, 8, 30490, 2);
    put(w, 10, 0xffff8100);
    put(w, 14, 48);
    put(w, 22, 0x01010200);
    put(w, 30, 16);
    w[34] = 1;
    w[37] = 0x10;
    put(w, 38, 0xb0090001);
    put(w, 42, 0x01000003);
    put(w, 50, 12);
    put(w, 54, 0x00090400);
    put(w, 58, 0xa030c760);
    w[63] = 6;
    put(w, 64, 30503, 2);
    return w;
}
void discovery() {
    const uint8_t on[] = {1, 0x81, 1, 1}, off[] = {1, 0x81, 1, 0};
    Tap tap = {};
    Bytes w = announcement();
    tap.receive(w.data(), w.size(), 0, 0);
    assert(!tap.display.live(1));
    tap.receive(on, 4, 0, 0);
    for (size_t n = 0; n < w.size(); ++n) {
        tap.display.receive(w.data(), n, 0);
        assert(!tap.display.live(0));
    }
    for (unsigned index :
         {0, 1, 2, 3, 5, 9, 12, 14, 23, 24, 30, 33, 34, 35, 37, 39, 41, 42, 53, 54, 55, 56, 61, 63, 65}) {
        Bytes bad = w;
        bad[index] ^= 0x80;
        tap.display.receive(bad.data(), bad.size(), 0);
        assert(!tap.display.live(0));
    }
    tap.receive(w.data(), w.size(), 0xfffffff0u, 0);
    assert(tap.display.live(0) && tap.display.live(2983) && !tap.display.live(2984));
    w[37] = 1; // second option run
    tap.receive(w.data(), w.size(), 500, 0);
    assert(tap.display.live(501));
    w[45] = 0;
    tap.receive(w.data(), w.size(), 520, 0);
    assert(!tap.display.live(520));
    w[45] = 1;
    tap.receive(w.data(), w.size(), 600, 0);
    assert(tap.display.live(1599) && !tap.display.live(1600));
    tap.receive(off, 4, 700, 0);
    assert(!tap.display.live(700));
    assert(!tap.monitor.gaps && !tap.monitor.requests && !tap.monitor.uncertain);
    puts("PASS passive B009 discovery, expiry, withdrawal and isolation from B006");
}
} // namespace
int main() {
    discovery();
    splitAndReplay();
    uncertain();
    validate();
    puts("PASS Tap filtering, split streams, retransmissions, overlap, gaps and cancellation");
}
