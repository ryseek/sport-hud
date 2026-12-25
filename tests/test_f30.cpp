#include "most_hud.hpp"
#include <assert.h>
#include <initializer_list>
#include <sys/socket.h>
#include <sys/wait.h>

using namespace sport;
using namespace sport::mosthud;

namespace {
static uint8_t input[Width * Height * 4];
static Picture picture;

// Independent reader. Check each pixel, padding and compression boundary.
void roundTrip32(bool nbt) {
    const unsigned w = nbt ? 184 : 250, h = nbt ? 89 : 116;
    assert(encode32(picture, input, nbt));
    const uint8_t* src = picture.bytes;
    assert(be16(src) == w && be16(src + 2) == h);
    unsigned at = 4;
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w;) {
            assert(at + 5 <= picture.size && src[at] > 128);
            const unsigned run = src[at++] - 128;
            assert(x + run <= w);
            const uint32_t pixel = (uint32_t(be16(src + at)) << 16) | be16(src + at + 2);
            at += 4;
            for (unsigned n = 0; n < run; ++n, ++x) {
                if ((!nbt && x < 31) || (nbt && x < 18)) assert(!pixel);
                assert(pixel == color32(input, x, y, w, h));
                if (y == h / 2 && x == w / 2 - 5) assert(pixel == 0xff0000fc);
            }
        }
    }
    assert((picture.size - 4) % 8 == 0 && picture.size - at < 8);
    while (at < picture.size) assert(!src[at++]);
}
void profiles() {
    Link l = {};
    l.output = F30Wa;
    for (unsigned w : {120u, 126u, 128u}) {
        unsigned h = w == 120 ? 72 : 77;
        assert(l.matchesSize(5, w, h));
        assert(l.matchesSize(6, w, h));
        assert(!l.matchesSize(6, w == 126 ? 120 : 126, h));
        assert(!l.matchesSize(5, 250, 116));
        assert(!l.matchesSize(19, 250, 116));
    }
    for (bool nbt : {true, false}) {
        l.output = nbt ? WbNbt : WbClassic;
        assert(l.instance() == (nbt ? 2 : 0));
        assert(!l.matchesSize(l.frame(), nbt ? 252 : 256, 116));
        assert(l.matchesSize(l.frame(), nbt ? 256 : 252, 116));
        assert(l.matchesSize(l.first(), nbt ? 184 : 250, nbt ? 89 : 116));
        assert(!l.matchesSize(l.first() + 1, 286, nbt ? 115 : 150));
        assert(l.matchesSize(l.frame(), 286, 185));
        assert(l.matchesSize(l.first() + 1, 286, nbt ? 115 : 150));
        assert(!l.matchesSize(l.first(), nbt ? 184 : 250, nbt ? 89 : 116));
        assert(!l.matchesSize(l.first() + 2, 286, nbt ? 115 : 150));
        roundTrip32(nbt);
    }
    // Fail closed on incompressible data instead of emitting a partial picture.
    uint32_t noise = 1;
    for (auto& v : input) {
        noise = noise * 1664525u + 1013904223u;
        v = uint8_t(noise >> 24);
    }
    assert(!encode32(picture, input, false) && !picture.size);
}

void record(int fd, const uint8_t* data, int length) {
    assert(write(fd, data, length) == length);
}

struct Probe {
    uint8_t instance, handle;
    unsigned width, height;
};

// Each reply must follow a read-only request addressed to the registered
// node. A partial match must never cause a visibility or drawing command.
void detect(unsigned mask, std::initializer_list<Probe> probes, Transport expected) {
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fd[0]);
        alarm(5);
        const uint8_t state[] = {1, 1, 0, 0, 4, 0, 0, 1, 0, 0, 0, 0};
        uint8_t registry[] = {1, 2, 0, 0, 1, 0, 0, 0, 0x20, 1, 0, 0x82, 0x20, 1, 2, 0x82};
        if (mask == 2) registry[10] = 2;
        if (mask == 3) registry[4] = 2;
        record(fd[1], state, sizeof(state));
        record(fd[1], registry, mask == 3 ? 16 : 12);
        unsigned serial = 0;
        for (const Probe& p : probes) {
            uint8_t b[256];
            assert(read(fd[1], b, sizeof(b)) == 26);
            assert(b[1] == 0x81 && b[3] == 6 && le16(b + 6) == 0x120 && b[8] == 0x82);
            assert(b[9] == p.instance && le16(b + 10) == Link::Size && be16(b + 24) == p.handle);
            assert(le32(b + 16) == ++serial);
            uint8_t result[12] = {1, 4};
            memcpy(result + 4, b + 16, 4);
            record(fd[1], result, sizeof(result));
            uint8_t answer[31] = {1, 3, 0, 13, 0x20, 1, 0, 1, 0x82, p.instance, 4, 12};
            const int selector = serial % 2;
            answer[20] = 6 + selector;
            answer[25] = p.handle;
            answer[26] = 1;
            answer[26 + selector] = uint8_t(p.width >> 8);
            answer[27 + selector] = uint8_t(p.width);
            answer[28 + selector] = uint8_t(p.height >> 8);
            answer[29 + selector] = uint8_t(p.height);
            record(fd[1], answer, 30 + selector);
        }
        uint8_t end[256];
        assert(read(fd[1], end, sizeof(end)) == 1 && end[0] == 'X');
        _exit(0);
    }
    close(fd[1]);
    Channel c = {};
    c.selfTest = 1;
    c.gear = 3;
    c.published = now();
    volatile int stop = 0;
    Link l = {};
    l.fd = fd[0];
    l.channel = &c;
    l.interrupted = &stop;
    l.output = Auto;
    const int rc = l.prepare();
    assert(!c.posted && !l.visible && !l.touched);
    if (expected == Auto)
        assert(rc == ChooseTransport && !c.linkVerified && !c.mostProfile);
    else {
        assert(!rc && c.linkVerified && c.mostProfile == unsigned(expected) && l.output == expected);
        const uint8_t gone[] = {1, 2, 0, 0, 0, 0, 0, 0};
        assert(l.receive(gone, sizeof(gone), 0) == MostLost);
    }
    assert(write(fd[0], "X", 1) == 1);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    close(fd[0]);
}

void testDetection() {
    detect(1, {{0, 5, 120, 72}, {0, 6, 120, 72}}, F30Wa);
    detect(2, {{2, 38, 256, 116}, {2, 44, 184, 89}, {2, 45, 184, 89}}, WbNbt);
    detect(2, {{2, 38, 286, 185}, {2, 44, 286, 115}, {2, 45, 286, 115}}, WbNbt);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 252, 116}, {0, 19, 250, 116}, {0, 20, 250, 116}},
           WbClassic);
    detect(1, {{0, 5, 116, 116}, {0, 6, 116, 116}, {0, 16, 286, 185}, {0, 19, 286, 150}, {0, 20, 286, 150}},
           WbClassic);
    detect(3, {{2, 38, 256, 116}, {0, 5, 0, 0}, {2, 44, 184, 89}, {2, 45, 184, 89}}, WbNbt);
    detect(3, {{2, 38, 0, 0}, {0, 5, 120, 72}, {0, 6, 120, 72}}, F30Wa);
    detect(3, {{2, 38, 256, 116}, {0, 5, 120, 72}}, Auto);
    detect(1, {{0, 5, 120, 72}, {0, 6, 126, 77}}, Auto);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 0, 0}}, Auto);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 286, 185}, {0, 19, 286, 150}, {0, 20, 286, 150}},
           Auto);
    detect(1, {{0, 5, 128, 77}, {0, 6, 128, 77}}, Auto);
    detect(2, {{2, 38, 286, 185}, {2, 44, 286, 115}, {2, 45, 286, 150}}, Auto);
    puts("PASS Auto profiles, overlapping dimensions, mixed terminals and incomplete matches");
}

void peer(int fd, Transport profile) {
    const bool nbt = profile == WbNbt, wb = profile != F30Wa;
    const uint8_t instance = nbt ? 2 : 0, first = nbt ? 44 : 19, frame = nbt ? 38 : 16;
    unsigned steps = 0, polys = 0, cleared = 0;
    const uint8_t state[] = {1, 1, 0, 0, 4, 0, 0, 1, 0, 0, 0, 0};
    const uint8_t registry[] = {1, 2, 0, 0, 1, 0, 0, 0, 0x20, 1, instance, 0x82};
    record(fd, state, sizeof(state));
    record(fd, registry, sizeof(registry));
    unsigned offset = 0, serial = 0, sizes = 0, shown = 0;
    int count = 0;
    while (++count < 270) {
        uint8_t b[256];
        int n = int(read(fd, b, sizeof(b)));
        assert(n >= 26 && b[0] == 1 && b[1] == 0x81 && !b[2] && b[3] == 6);
        assert(!le16(b + 4) && le16(b + 6) == 0x120 && b[8] == 0x82 && b[9] == instance);
        assert(le32(b + 16) == ++serial && n == 24 + int(le16(b + 20)));
        uint8_t result[12] = {1, 4};
        memcpy(result + 4, b + 16, 4);
        const unsigned method = le16(b + 10);
        uint8_t reply[30] = {1, 3, 0, 13, 0x20, 1, 0, 1, 0x82};
        reply[9] = instance;
        put16(reply + 10, method);
        if (method == Link::Size) {
            assert(n == 26 && sizes < 3);
            if (wb) {
                unsigned expected[] = {frame, first, first + 1u};
                assert(be16(b + 24) == expected[sizes]);
            } else
                assert(be16(b + 24) == 5u + sizes && sizes < 2);
            reply[20] = 6;
            reply[25] = b[25];
            if (wb) {
                reply[26] = !sizes && nbt;
                reply[27] = sizes ? (nbt ? 184 : 250) : (nbt ? 0 : 252);
                reply[29] = sizes && nbt ? 89 : 116;
            } else {
                reply[27] = 120;
                reply[29] = 72;
            }
            ++sizes;
            record(fd, reply, 30);
        } else if (method == Link::Image) {
            assert(wb && sizes == 3 && n > 34 && be16(b + 24) == first + steps && !le32(b + 26));
            assert(b[30] == 0x81);
            assert(b[31] == 1 + offset / Picture::Part && b[32] == (picture.size + 199) / 200 && !b[33]);
            assert(offset + n - 34 <= picture.size && !memcmp(b + 34, picture.bytes + offset, n - 34));
            offset += n - 34;
            reply[20] = 4;
            reply[25] = first + steps;
            reply[27] = b[31];
            record(fd, reply, 28);
        } else if (wb && method == Link::Step) {
            assert(n == 29 && !be16(b + 24) && !b[26] && b[27] == frame && b[28] == 1);
            assert(offset == picture.size && shown == (steps ? 5u : 2u));
            ++steps;
            offset = 0;
        } else if (wb) {
            const unsigned expected[] = {first, frame, first + 1u, first, frame, frame, first + 1u};
            assert(n == 27 && method == Link::Show && shown < 7 && be16(b + 24) == expected[shown]);
            assert(b[26] == (shown < 5 && shown != 3));
            assert(shown < 5 ? offset == picture.size : steps == 2);
            ++shown;
        } else {
            assert(sizes == 2);
            const unsigned h = be16(b + 24);
            switch (method) {
            case Link::Show: {
                const unsigned expected[] = {5, 1, 1};
                assert(n == 27 && shown < 3 && h == expected[shown] && b[26] == (shown == 1));
                ++shown;
                break;
            }
            case Link::Erase:
                assert(h == 5 + cleared % 2 && n == 26);
                ++cleared;
                break;
            case Link::Pen:
                assert(n == 27 && b[26] == 0 && h == 5 + steps);
                break;
            case Link::Color:
                assert(n == 27 && h == 5 + steps && b[26] == wa::White);
                break;
            case Link::Polygon:
                assert(n == 46 && h == 5 + steps && be16(b + 26) == 0 && b[28] == 3 && b[29] == 4);
                ++polys;
                break;
            case Link::Swap:
                assert(n == 28 && h == 6 - steps && be16(b + 26) == 5 + steps && polys == steps + 1);
                ++steps;
                break;
            default:
                assert(false);
            }
        }
        record(fd, result, sizeof(result)); // terminal answer may arrive before the send result
        if (wb ? shown == 7 : cleared == 4 && shown == 3 && steps == 2) return;
    }
    assert(false);
}
void testLink(Transport profile) {
    Channel c = {};
    c.gear = 3;
    c.published = now();
    volatile int stop = 0;
    Link l = {};
    l.output = profile;
    l.channel = &c;
    l.interrupted = &stop;
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        alarm(5);
        close(fd[0]);
        peer(fd[1], profile);
        // Keep the Manager socket open until its final RESULT has been consumed.
        char done;
        assert(read(fd[1], &done, 1) == 1 && done == 'X');
        _exit(0);
    }
    close(fd[1]);
    l.fd = fd[0];
    assert(!l.prepare() && c.linkVerified && !c.posted);
    for (unsigned pass = 0; pass < 2; ++pass) {
        c.published = now();
        if (profile == F30Wa) {
            wa::Picture pic = {};
            wa::Point points[] = {{1, 1}, {5, 1}, {5, 5}, {1, 5}};
            pic.add(wa::White, points, 4);
            assert(!l.postVectors(pic));
        } else
            assert(!l.post(picture));
        assert(c.posted);
    }
    c.stopRequested = 1;
    assert(!l.hide());
    assert(write(fd[0], "X", 1) == 1);
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd[0]);
}
void testDials() {
    wa::Picture p = {}, other = {};
    Frame f = emptyFrame(diesel());
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        Frame blank = emptyFrame(f.settings);
        assert(wa::Dial(other, blank).render());
        for (int x = 0; x <= 16000; x += 25) {
            f.rpm = x;
            f.gear = (x / 25) % 13;
            f.settings.scale.maximum = (5500 + 500 * (x / 25 % 6));
            f.settings.scale.red = f.settings.scale.maximum - 1000;
            f.settings.color = (x / 25) % 3;
            f.oil = (x / 25) % 251 - 50;
            f.engine = 200;
            f.torque = x % 4001 - 2000;
            f.lateral = x % 13001 - 6500;
            f.longitudinal = x % 50 ? Missing : 6500;
            assert(wa::Dial(p, f).render() && p.count && !p.failed);
            assert(!p.sameAs(other));
            for (unsigned i = 0; i < p.count; ++i) {
                const wa::Polygon& shape = p.shapes[i];
                assert(shape.count >= 3 && shape.count <= wa::MaxPoints);
                uint8_t bytes[6 + 4 * wa::MaxPoints];
                unsigned size = shape.packet(bytes, 6, i);
                assert(size == 6u + shape.count * 4u && be16(bytes) == 6 && be16(bytes + 2) == i &&
                       bytes[4] == 3);
                for (unsigned j = 0; j < shape.count; j++) {
                    assert(be16(bytes + 6 + j * 4) < wa::W && be16(bytes + 8 + j * 4) < wa::H);
                }
            }
        }
    }
    f.settings.layout = Classic;
    assert(wa::Dial(p, f).render());
    f.oil = Missing;
    assert(wa::Dial(other, f).render() && p.sameAs(other));
    f.settings.layout = Sprint;
    assert(!wa::Dial(p, f).render());
    puts("PASS six 6WA dials, all gears, empty data, ranges, bounded coordinates and unchanged picture");
}
void testFaults() {
    Link l = {};
    l.output = F30Wa;
    l.node = 0x120;
    l.self = 0x100;
    Link::Request q = {Link::Image, 19, 3, false, false};
    uint8_t reply[30] = {1, 3, 0, 13, 0x20, 1, 0, 1, 0x82, 0, 5, 12};
    reply[20] = 4;
    reply[25] = 19;
    reply[27] = 2;
    assert(!l.receive(reply, 28, &q) && !q.answered);
    reply[27] = 3;
    reply[26] = 1;
    assert(l.receive(reply, 28, &q) == MostRejected && !q.answered);
    reply[26] = 0;
    reply[4] = 0x23;
    assert(!l.receive(reply, 28, &q) && !q.answered);
    reply[4] = 0x20;
    assert(l.receive(reply, 27, &q) == MostLost);
    assert(!l.receive(reply, 28, &q) && q.answered);
    q.method = Link::Size;
    q.answered = false;
    reply[10] = 4;
    reply[20] = 6;
    assert(l.receive(reply, 30, &q) == UnsupportedSink);
    reply[3] = 9;
    assert(l.receive(reply, 30, &q) == MostRejected);
    reply[3] = 6;
    reply[10] = 5;
    put16(reply + 6, 0x120);
    put16(reply + 4, 0x101);
    assert(l.receive(reply, 30, &q) == MostBusy);
    uint8_t registry[] = {1, 2, 0, 0, 2, 0, 0, 0, 0x20, 1, 0, 0x82, 0x21, 1, 0, 0x82};
    assert(l.receive(registry, sizeof(registry), 0) == MostLost);
}
} // namespace
int main() {
    for (int y = 0; y < Height; ++y)
        for (int x = 0; x < Width; ++x) {
            uint8_t* p = input + 4 * (y * Width + x);
            if (y > 140 && y < 170 && x > 140 && x < 300) p[2] = 255;
            if (x > 230 && x < 248) p[1] = 255;
        }
    testDials();
    testFaults();
    testDetection();
    testLink(F30Wa);
    for (Transport profile : {WbNbt, WbClassic}) {
        assert(encode32(picture, input, profile == WbNbt));
        testLink(profile);
    }
    profiles();
    puts("PASS F-series 6WA and 6WB pixels, vector swaps, segment ACKs, handoff and cleanup");
}
