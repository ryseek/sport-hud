#include "most_hud.hpp"
#include <assert.h>
#include <initializer_list>
#include <sys/socket.h>
#include <sys/wait.h>

using namespace sport;
using namespace sport::mosthud;

// The link's 6WB-only branch references the large video renderer. This
// test builds without the video artwork and must never enter that branch.
void sport::draw(uint8_t*, const Frame&, bool) {
    assert(false && "unexpected video artwork");
}

namespace {
static uint8_t input[Width * Height * 4];
static Picture picture;

// Independent reader. Check each pixel, padding and compression boundary.
void roundTrip32(bool nbt, bool wide) {
    const Canvas area(nbt, wide);
    unsigned w = wide ? 286 : nbt ? 184 : 250;
    unsigned h = wide ? (nbt ? 115 : 150) : nbt ? 89 : 116;
    unsigned left = wide ? (nbt ? 116 : 121) : nbt ? 32 : 92;
    unsigned top = wide ? (nbt ? 22 : 53) : nbt ? 0 : 22;
    assert(encode32(picture, input, nbt, wide));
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
                if (x < left || x >= left + 120 || y < top || y >= top + 72) assert(!pixel);
                assert(pixel == color32(input, x, y, area));
                if (y == top + 36 && x == left + 55) assert(pixel == 0xff0000fc);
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
        roundTrip32(nbt, false);
        roundTrip32(nbt, true);
    }
    // Even incompressible artwork fits the 255-part limit with transparent margins.
    uint32_t noise = 1;
    for (auto& v : input) {
        noise = noise * 1664525u + 1013904223u;
        v = uint8_t(noise >> 24);
    }
    for (bool nbt : {true, false})
        for (bool wide : {true, false}) {
            assert(encode32(picture, input, nbt, wide));
            assert(picture.size && picture.size <= Picture::Limit);
        }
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
void detect(unsigned mask, std::initializer_list<Probe> probes, Transport expected,
            int failure = ChooseTransport, Transport setting = Auto, Body body = AnyBody,
            bool bitmap = false) {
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
    c.display = {body, bitmap, false};
    c.gear = 3;
    c.published = now();
    volatile int stop = 0;
    Link l = {};
    l.fd = fd[0];
    l.channel = &c;
    l.interrupted = &stop;
    l.output = setting;
    const int rc = l.prepare();
    assert(!c.posted && !l.visible && !l.touched);
    if (expected == Auto)
        assert(rc == failure && !c.linkVerified && !c.mostProfile);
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
    detect(1, {{0, 16, 252, 116}, {0, 19, 250, 116}, {0, 20, 250, 116}, {0, 5, 126, 77}, {0, 6, 126, 77}},
           WbClassic, 0, WbClassic, F30);
    detect(1, {{0, 16, 286, 185}, {0, 19, 286, 150}, {0, 20, 286, 150}, {0, 5, 116, 116}, {0, 6, 116, 116}},
           WbClassic, 0, WbClassic, F10);
    detect(2,
           {{2, 38, 256, 116},
            {2, 44, 184, 89},
            {2, 45, 184, 89},
            {2, 23, 250, 116},
            {2, 31, 120, 72},
            {2, 32, 120, 72}},
           WbNbt, 0, WbNbt, F30);
    detect(2,
           {{2, 38, 286, 185},
            {2, 44, 286, 115},
            {2, 45, 286, 115},
            {2, 23, 292, 185},
            {2, 31, 176, 116},
            {2, 32, 176, 116}},
           WbNbt, 0, WbNbt, F10);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 250, 116}}, F30Wa, 0, F30Wa, AnyBody, true);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 252, 116}}, Auto, UnsupportedSink, F30Wa, AnyBody,
           true);
    detect(1, {{0, 5, 120, 72}, {0, 6, 120, 72}}, Auto, UnsupportedSink, F30Wa, AnyBody, true);
    detect(1, {{0, 16, 252, 116}}, Auto, UnsupportedSink, WbClassic, F10);
    detect(1, {{0, 16, 286, 185}}, Auto, UnsupportedSink, WbClassic, F30);
    detect(2, {{2, 38, 256, 116}}, Auto, UnsupportedSink, WbNbt, F10);
    detect(2, {{2, 38, 286, 185}}, Auto, UnsupportedSink, WbNbt, F30);
    detect(1, {{0, 5, 120, 72}, {0, 6, 120, 72}}, F30Wa);
    detect(2,
           {{2, 38, 256, 116},
            {2, 44, 184, 89},
            {2, 45, 184, 89},
            {2, 23, 250, 116},
            {2, 31, 120, 72},
            {2, 32, 120, 72}},
           WbNbt);
    detect(2,
           {{2, 38, 286, 185},
            {2, 44, 286, 115},
            {2, 45, 286, 115},
            {2, 23, 292, 185},
            {2, 31, 176, 116},
            {2, 32, 176, 116}},
           WbNbt);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 252, 116}, {0, 19, 250, 116}, {0, 20, 250, 116}},
           WbClassic);
    detect(1, {{0, 5, 116, 116}, {0, 6, 116, 116}, {0, 16, 286, 185}, {0, 19, 286, 150}, {0, 20, 286, 150}},
           WbClassic);
    detect(3,
           {{2, 38, 256, 116},
            {0, 5, 0, 0},
            {2, 44, 184, 89},
            {2, 45, 184, 89},
            {2, 23, 250, 116},
            {2, 31, 120, 72},
            {2, 32, 120, 72}},
           WbNbt);
    detect(3, {{2, 38, 0, 0}, {0, 5, 120, 72}, {0, 6, 120, 72}}, F30Wa);
    detect(3, {{2, 38, 256, 116}, {0, 5, 120, 72}}, Auto);
    detect(3, {{2, 38, 0, 0}, {0, 5, 0, 0}}, Auto, NoSurface);
    detect(1, {{0, 5, 120, 72}, {0, 6, 126, 77}}, Auto, UnsupportedSink);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 0, 0}}, F30Wa);
    detect(1, {{0, 5, 176, 126}, {0, 6, 176, 126}}, Auto, ClusterRoute);
    detect(1, {{0, 4, 126, 77}, {0, 5, 126, 77}}, F11Wa, 0, F11Wa);
    detect(1, {{0, 4, 126, 77}, {0, 5, 120, 72}}, Auto, UnsupportedSink, F11Wa);
    detect(1, {{0, 4, 176, 126}}, Auto, ClusterRoute, F11Wa);
    detect(1, {{0, 5, 126, 77}, {0, 6, 126, 77}, {0, 16, 286, 185}}, Auto, UnsupportedSink);
    detect(1, {{0, 5, 128, 77}, {0, 6, 128, 77}}, F30Wa);
    detect(2, {{2, 38, 286, 185}, {2, 44, 286, 115}, {2, 45, 286, 150}}, Auto, UnsupportedSink);
    detect(2,
           {{2, 38, 256, 116},
            {2, 44, 184, 89},
            {2, 45, 184, 89},
            {2, 23, 250, 116},
            {2, 31, 120, 72},
            {2, 32, 176, 116}},
           Auto, UnsupportedSink);
    detect(2, {{2, 38, 286, 185}, {2, 44, 286, 115}, {2, 45, 286, 115}, {2, 23, 0, 0}}, Auto, NoSurface);
    puts("PASS Auto profiles, overlapping dimensions, mixed terminals and incomplete matches");
}

void peer(int fd, Transport profile) {
    const bool nbt = profile == WbNbt, wb = profile == WbNbt || profile == WbClassic;
    const unsigned icon = profile == F11Wa ? 4 : 5;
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
            assert(n == 26 && sizes < (nbt ? 6u : wb ? 5u : 2u));
            if (wb) {
                unsigned expected[] = {frame, first, first + 1u, nbt ? 23u : 5u, nbt ? 31u : 6u, 32u};
                assert(be16(b + 24) == expected[sizes]);
            } else
                assert(be16(b + 24) == icon + sizes && sizes < 2);
            reply[20] = 6;
            reply[25] = b[25];
            if (wb && sizes >= 3) {
                reply[27] = nbt ? (sizes == 3 ? 250 : 120) : 126;
                reply[29] = nbt ? (sizes == 3 ? 116 : 72) : 77;
            } else if (wb) {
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
            assert(wb && sizes == (nbt ? 6u : 5u) && n > 34 && be16(b + 24) == first + steps &&
                   !le32(b + 26));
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
                const unsigned expected[] = {icon, 1, 1};
                assert(n == 27 && shown < 3 && h == expected[shown] && b[26] == (shown == 1));
                ++shown;
                break;
            }
            case Link::Erase:
                assert(h == icon + cleared % 2 && n == 26);
                ++cleared;
                break;
            case Link::Pen:
                assert(n == 27 && b[26] == 0 && h == icon + steps);
                break;
            case Link::Color:
                assert(n == 27 && h == icon + steps && b[26] == wa::White);
                break;
            case Link::Polygon:
                assert(n == 46 && h == icon + steps && be16(b + 26) == 0 && b[28] == 3 && b[29] == 4);
                ++polys;
                break;
            case Link::Swap:
                assert(n == 28 && h == icon + 1 - steps && be16(b + 26) == icon + steps &&
                       polys == steps + 1);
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
        c.gear = pass ? 8 : 4; // D, then fourth, on the same connection.
        c.published = now();
        if (profile == F30Wa || profile == F11Wa) {
            wa::Picture pic = {};
            wa::Point points[] = {{1, 1}, {5, 1}, {5, 5}, {1, 5}};
            pic.add(wa::White, points, 4);
            assert(!l.postVectors(pic, c.gear));
        } else {
            const uint8_t handle = l.first() + (l.visible == 1);
            assert(!l.upload(picture, handle));
            assert(!l.present(handle, c.gear));
        }
        assert(bool(c.posted) == (profile == F30Wa || profile == F11Wa));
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
            f.gear = (x / 25) % 15;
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
void testF30NativeDials() {
    Link link = {};
    wa::Picture p = {}, other = {};
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    f.rpm = 704;
    f.oil = 105;
    f.engine = 97;
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        // A 126-wide F11 and F30 sizes other than 126 retain the old artwork.
        assert(wa::Dial(other, f).render());
        for (Transport mode : {F11Wa, F30Wa}) {
            link.output = mode;
            for (unsigned w : {120u, 128u, 126u}) {
                link.waWidth = w;
                assert(link.drawDials(p, f));
                assert(p.sameAs(other) == !(mode == F30Wa && w == 126));
            }
        }
        assert(link.drawDials(other, f) && p.sameAs(other));
        Frame blank = emptyFrame(f.settings);
        assert(link.drawDials(p, blank) && !p.sameAs(other));
        for (int i = 0; i <= 1600; ++i) {
            Frame v = f;
            v.rpm = 10 * i;
            v.gear = i % 15;
            v.settings.scale.maximum = 3000 + (i % 19) * 500;
            v.settings.scale.red = i % 2 ? 1500 : v.settings.scale.maximum;
            v.settings.color = i % 3;
            v.lateral = i % 4 < 2 ? -6500 + 8 * i : Missing;
            v.longitudinal = i % 2 ? 6500 : Missing;
            v.torque = i % 2 ? -2000 : 2000;
            v.oil = i % 251 - 50;
            v.engine = i % 2 ? Missing : 200;
            assert(link.drawDials(p, v) && p.count && !p.failed);
            unsigned commands = 3, ink = 0; // clear, pen and swap
            for (unsigned k = 0; k < p.count; ++k) {
                const wa::Polygon& shape = p.shapes[k];
                commands += 1 + (ink != shape.ink);
                ink = shape.ink;
                assert(k == 0 ? ink == 9 : ink == 3 || ink == 5 || ink == 6 || ink == 11);
                assert(shape.count >= 3 && shape.count <= wa::MaxPoints);
                // A full 126 x 77 frame passes the size probe but can lose
                // the last digit or the bottoms of letters on the glass.
                uint8_t bytes[6 + 4 * wa::MaxPoints];
                shape.packet(bytes, 5, k, 0, 0, 126);
                for (unsigned j = 0; j < shape.count; ++j) {
                    wa::Point v = shape.points[j];
                    if (!k)
                        assert(v.x < 126 && v.y < 77); // background covers only this icon
                    else
                        assert(v.x >= 2 && v.x <= 115 && v.y >= 1 && v.y <= 63);
                    assert(be16(bytes + 6 + 4 * j) == v.x && be16(bytes + 8 + 4 * j) == v.y);
                }
            }
            assert(commands <= 50); // Includes a colour and polygon for the restart shield.
        }
    }
    f.settings.layout = MView;
    // M View only shows RPM on the rail and shift lights. A one-RPM
    // change within the same rail pixel should not trigger a redraw.
    assert(link.drawDials(p, f));
    f.rpm = 705;
    assert(link.drawDials(other, f) && p.sameAs(other));
    f.rpm = 2250;
    assert(link.drawDials(other, f) && !p.sameAs(other));
    // The first numbered M View tick is just above the gear at the
    // 4000, 8000 and 12000 limits. It must not disappear at the bend.
    for (int limit : {4000, 8000, 12000}) {
        f.settings.scale = {limit, limit - 500};
        assert(link.drawDials(p, f));
        bool firstTickLabel = false;
        for (unsigned i = 0; i < p.count; ++i) {
            const wa::Polygon& shape = p.shapes[i];
            for (unsigned j = 0; j < shape.count; ++j) {
                wa::Point v = shape.points[j];
                if (v.x >= 27 && v.x <= 34 && v.y >= 26 && v.y <= 37) firstTickLabel = true;
            }
        }
        assert(firstTickLabel);
    }
    puts("PASS F30 126x77 windshield margins, wire coordinates, command budget and profile isolation");
}

void testF30Palette() {
    Frame f = emptyFrame(diesel());
    f.gear = 8;
    f.rpm = 2800;
    f.oil = 92;
    f.engine = 89;
    f.lateral = 424;
    f.longitudinal = -291;
    f.torque = 340;
    wa::Picture pic = {};
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        f.settings.color = 0;
        assert(wa::Dial126(pic, f).render());
        bool orange = false, white = false;
        for (unsigned i = 0; i < pic.count; ++i) {
            orange |= pic.shapes[i].ink == 5;
            white |= pic.shapes[i].ink == 6;
        }
        assert(orange && white);
    }

    f.settings.layout = Warmup;
    for (int color = 0; color < 3; ++color) {
        f.settings.color = color;
        assert(wa::Dial126(pic, f).render());
        // Header, oil reading and RPM suffix, in menu order.
        assert(pic.shapes[0].ink == (color == 0 ? 5 : 6));
        assert(pic.shapes[10].ink == (color == 2 ? 5 : 6));
        assert(pic.shapes[pic.count - 1].ink == pic.shapes[0].ink);
        for (bool layered : {false, true}) {
            assert(layered ? wb::Overlay(pic, f).render() : wa::Dial(pic, f).render());
            for (unsigned i = 0; i < pic.count; ++i)
                assert((pic.shapes[i].ink >= 2 && pic.shapes[i].ink <= 4) ||
                       (layered && pic.shapes[i].ink == 9));
        }
    }
    puts("PASS F30 compact palette, all three accent settings and legacy palette isolation");
}
// Independent reader for the 6WA RGB555 stream. Check the word order,
// padded stride and complete packet boundaries for each generated background.
static void checkRle16(const Picture& bitmap, uint16_t (*decoded)[128] = nullptr) {
    const unsigned size = bitmap.size;
    assert(size >= 8 && size <= Picture::Limit && !(size % 4));
    assert(be16(bitmap.bytes) == 126 && be16(bitmap.bytes + 2) == 77);
    unsigned i = 4, n = 0, lit = 0;
    unsigned top[11] = {};
    auto byte = [&]() {
        assert(i < size);
        return bitmap.bytes[(i++) ^ 3];
    };
    while (n < wa::ColourDial::Pixels) {
        unsigned tag = byte(), count = (tag & 127) + 1;
        unsigned pixel = 0;
        for (unsigned j = 0; j < count; ++j) {
            if (!j || !(tag & 128)) {
                unsigned hi = byte();
                pixel = (hi << 8) | byte();
            }
            unsigned x = (n ^ 1) % 128, y = n / 128;
            assert(y < 77);
            if (decoded) decoded[y][x] = uint16_t(pixel);
            if (pixel) {
                assert(pixel & 0x8000);
                assert(x >= 2 && x <= 115 && y >= 1 && y <= 63);
                // Leave room for each layout's own lamps or labels. A
                // second full-width reference bar would occupy this row.
                if (y < 11) assert(++top[y] < 90);
                ++lit;
            }
            ++n;
        }
    }
    assert(n == wa::ColourDial::Pixels && lit > 550 && size - i < 4);
    while (i < size) assert(byte() == 0);
}

static void testDialReadability() {
    using Plate = wa::ColourDial;
    Frame f = emptyFrame(diesel());
    f.rpm = 4650;
    f.gear = 8;
    wa::Picture pic = {};
    for (int color = 0; color < 3; ++color) {
        f.settings.color = color;
        for (int red : {4500, 5000, 6500}) {
            f.settings.scale = {7000, red};
            Plate dial(pic, f);
            assert(dial.tint(red - 501) == Plate::Snow && dial.rpmInk(red - 501) == wa::White);
            assert(dial.tint(red - 500) == Plate::Gold && dial.rpmInk(red - 500) == 11);
            assert(dial.tint(red - 1) == Plate::Gold && dial.rpmInk(red - 1) == 11);
            assert(dial.tint(red) == Plate::Red && dial.rpmInk(red) == wa::Amber);
        }
    }
    f.settings.color = 0;
    f.settings.scale = {6000, 5000};
    for (int layout : {Output, Warmup}) {
        f.settings.layout = layout;
        Plate dial(pic, f);
        dial.live();
        assert(!pic.failed && dial.base(9, 54) == 0);
        bool gear = false, number = false;
        for (unsigned i = 1; i < pic.count; ++i) {
            const auto& shape = pic.shapes[i];
            for (int j = 0; j < shape.count; ++j) {
                const auto& p = shape.points[j];
                if (p.y < 47 || (p.x >= 22 && p.x <= 23) || p.x >= 86) continue;
                if (p.x <= 16) {
                    assert(shape.ink == 6);
                    gear = true;
                } else {
                    assert(p.x >= 28 && shape.ink == 11);
                    number = true;
                }
            }
        }
        assert(gear && number);
    }
    puts("PASS RPM warning thresholds, 6WA bitmap gear contrast and digit spacing");
}

// Each gauge has its own full-colour plate. No gear, acceleration,
// temperature, torque or engine speed may be baked into the static layer.
static void testLayerIsolation() {
    Frame f = emptyFrame(diesel());
    f.rpm = 702;
    f.gear = 3;
    f.oil = 93;
    f.engine = 94;
    wa::Picture pic = {};
    static Picture reference[6];
    int i = 0;
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        assert(wa::ColourDial(pic, f).encode(reference[i]));
        for (int j = 0; j < i; ++j)
            assert(reference[i].size != reference[j].size ||
                   memcmp(reference[i].bytes, reference[j].bytes, reference[i].size));
        Frame other = f;
        other.settings.layout = layout == Classic ? MView : Classic;
        assert(!Link::samePlate(f, other));
        other = f;
        other.rpm = 5300;
        other.gear = 8;
        other.oil = 120;
        other.engine = 105;
        other.lateral = 423;
        other.longitudinal = -232;
        other.torque = 320;
        assert(Link::samePlate(f, other));
        for (bool native : {false, true}) {
            wa::ColourDial dial(pic, other, native);
            assert(dial.encode(picture));
            assert(reference[i].size == picture.size &&
                   !memcmp(reference[i].bytes, picture.bytes, picture.size));
            assert(dial.originX(native) == (native ? 92 : 98));
            assert(dial.originY(native) == (native ? 22 : 27));
            assert(dial.cover() == (native ? 1 : 9));
            dial.live();
            assert(pic.count && !pic.failed);
            if (native) assert(pic.shapes[0].ink == 9 && pic.shapes[0].count == 4);
        }
        ++i;
    }
    assert(i == 6);
    // The F30 fit covers the retained artwork even with one pixel of
    // uncertainty either way. The other fit's blank background is opaque.
    assert(wa::Dial126(pic, f).render(true));
    const auto& shield = pic.shapes[0];
    assert(shield.ink == 9 && shield.points[0].x <= 1 && shield.points[0].y == 0 &&
           shield.points[2].x >= 116 && shield.points[2].y >= 64);
    assert(wa::Dial126(pic, f).render(false));
    for (unsigned j = 0; j < pic.count; ++j) assert(pic.shapes[j].ink != 9);
    puts("PASS six distinct static RGB plates, live data isolation, keyed masks and restart shield");
}

// Sample the final foreground at a pixel centre, including the native
// transparent window or the windshield restart shield underneath the lamps.
static int foregroundAt(const wa::Picture& pic, int x, int y) {
    for (unsigned i = pic.count; i; --i) {
        const auto& p = pic.shapes[i - 1];
        if (wa::ColourDial::inside(p, x + .5, y + .5)) return p.ink;
        // A retraced horizontal rim has no area but the terminal still
        // paints each pixel along the edge, including both endpoints.
        for (int j = 0; j < p.count; ++j) {
            const wa::Point a = p.points[j], b = p.points[(j + 1) % p.count];
            if (a.y == y && b.y == y && (x - a.x) * (x - b.x) <= 0) return p.ink;
        }
    }
    return 0;
}

static void testWarningLamps() {
    // Independent centre samples for the two Classic arcs and the slanted
    // M View bank. Its last red lamp spans the width of two narrow cells.
    static const wa::Point arc[] = {{10, 16}, {23, 10}, {37, 6},  {51, 4},
                                    {66, 4},  {80, 6},  {94, 10}, {107, 16}};
    static const wa::Point rgbArc[] = {{8, 17}, {22, 11}, {36, 7},  {51, 5},
                                       {66, 5}, {81, 7},  {95, 11}, {109, 17}};
    static const wa::Point row[] = {{39, 4}, {47, 4}, {55, 4}, {63, 4}, {71, 4},
                                    {79, 4}, {87, 4}, {95, 4}, {106, 4}};
    uint16_t pixels[77][128];
    wa::Picture pic = {};
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    for (int layout : {Classic, MView}) {
        f.settings.layout = layout;
        const int count = layout == Classic ? 8 : 9;
        for (int red : {4500, 5000, 5250, 7000}) {
            f.settings.scale = {7000, red};
            f.rpm = 704;
            wa::ColourDial plate(pic, f);
            assert(plate.encode(picture));
            checkRle16(picture, pixels);
            auto check = [&](int rpm, int lit) {
                f.rpm = rpm;
                for (bool native : {false, true}) {
                    for (bool hybrid : {false, true}) {
                        if (hybrid)
                            wa::ColourDial(pic, f, native).live();
                        else
                            assert(wa::Dial126(pic, f).render(!native));
                        assert(!pic.failed && pic.count);
                        for (int i = 0; i < count; ++i) {
                            const auto p = layout == MView ? row[i] : hybrid ? rgbArc[i] : arc[i];
                            const int open = native ? 9 : 0;
                            const int color = i < 6 ? 11 : 5;
                            const int on = hybrid ? open : color;
                            const int off = hybrid ? (native ? 1 : 9) : (native ? 0 : 9);
                            assert(foregroundAt(pic, p.x, p.y) == (i < lit ? on : off));
                            if (hybrid)
                                assert(pixels[p.y][p.x] == plate.pixel(i < 6 ? plate.Gold : plate.Red));
                            if (i < lit) continue;
                            // An unlit cell is hollow, but its outline stays visible.
                            bool outline = false;
                            for (int y = p.y - 3; y <= p.y + 3; ++y)
                                if (foregroundAt(pic, p.x, y) == on && (!hybrid || pixels[y][p.x]))
                                    outline = true;
                            assert(outline);
                        }
                    }
                }
            };
            check(704, 0);
            for (int i = 0; i < 6; ++i) {
                const int threshold = red - 500 + i * 500 / 6;
                check(threshold - 1, i);
                check(threshold, i + 1);
            }
            check(red - 1, 6);
            check(red, count);
            check(red + 1, count);
        }
    }
    // Above red all shift lamps stay solid, but the lower index must
    // still move. Identical frames would be suppressed by the sender.
    f.settings.scale = {6000, 5000};
    for (int layout : {Classic, MView}) {
        f.settings.layout = layout;
        for (bool hybrid : {false, true}) {
            for (bool native : {false, true}) {
                wa::Picture prev = {};
                for (int rpm : {5000, 5300, 5600, 6000}) {
                    f.rpm = rpm;
                    if (hybrid)
                        wa::ColourDial(pic, f, native).live();
                    else
                        assert(wa::Dial126(pic, f).render(!native));
                    assert(!pic.failed && pic.count && !pic.sameAs(prev));
                    prev = pic;
                }
            }
        }
    }
    puts("PASS 6WA Classic and M View hollow lamps, warning thresholds and RPM motion above red");
}

static void testBitmapChoice() {
    Channel c = {};
    Link l = {};
    l.channel = &c;
    l.output = F30Wa;
    l.waWidth = 126;
    c.display.waBitmap = true;
    c.linkVerified = 1;
    Frame f = emptyFrame(diesel());
    f.gear = 8;
    f.rpm = 4650;
    f.engine = 89;
    f.oil = 92;
    f.torque = 340;
    f.lateral = 424;
    f.longitudinal = -291;
    wa::Picture pic = {}, prev = {};
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        for (int max : {5500, 6000, 6500, 7000, 7500, 8000}) {
            for (int red : {4500, 4750, 5000, 5250, 6000, 7000}) {
                f.settings.scale = {max, red > max ? max : red};
                assert(wa::ColourDial(pic, f).encode(picture));
                checkRle16(picture);
                for (bool native : {false, true}) {
                    c.display.waNative = native;
                    for (int r = 0; r <= max + 50; r += 37) {
                        f.rpm = r;
                        assert(l.drawDials(pic, f) && pic.count);
                        unsigned commands = 2, ink = 0;
                        for (unsigned i = 0; i < pic.count; ++i) {
                            const auto& shape = pic.shapes[i];
                            assert(shape.count >= 3 && shape.count <= wa::MaxPoints);
                            assert(shape.ink == 1 || shape.ink == 9 || shape.ink == 6 || shape.ink == 5 ||
                                   shape.ink == 11);
                            commands += 1 + (ink != shape.ink);
                            ink = shape.ink;
                            for (unsigned j = 0; j < shape.count; ++j) {
                                auto pt = shape.points[j];
                                assert(pt.x < 126 && pt.y < 77);
                                if (ink != 9 && ink != 1) assert(pt.y <= 63);
                            }
                        }
                        assert(commands <= 22);
                    }
                }
            }
        }
        f.settings.scale = {6000, 5000};
        f.rpm = 704;
        assert(l.drawDials(prev, f));
        f.rpm = 4650;
        assert(l.drawDials(pic, f) && !prev.sameAs(pic));
        f.gear = 9;
        assert(l.drawDials(prev, f) && !prev.sameAs(pic));
        f.gear = 8;
    }
    f.gear = 3;
    f.settings.palette = true;
    c.display.waNative = true;
    assert(l.drawDials(pic, f) && l.calibrating && pic.count == 26 && pic.shapes[0].ink == 4);
    c.display.waNative = false;
    assert(l.drawDials(pic, f) && l.calibrating && pic.count == 27 && pic.shapes[0].ink == 9);
    c.linkVerified = 0;
    l.waWidth = 120;
    c.mostProfile = F30Wa;
    assert(!l.readyToDraw());
    c.display.waBitmap = false;
    assert(l.readyToDraw());
    c.display.waBitmap = true;
    l.automatic = true;
    assert(!l.bitmap());
    puts("PASS F30 6WA bitmap selection, 216 scale/layout combinations, both fits and calibration");
}

// Change layout just as the first upload becomes visible behind the
// shield. Only the replacement, the next layout and the chart may
// reach the foreground. RPM changes must leave the chart untouched.
void testBitmapChartHold() {
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    auto* c = static_cast<Channel*>(
        mmap(0, sizeof(Channel), PROT_READ | PROT_WRITE, MAP_ANON | MAP_SHARED, -1, 0));
    assert(c != MAP_FAILED);
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    f.rpm = 736;
    f.settings.layout = Warmup;
    c->display.waBitmap = true;
    c->publish(f, now());
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fd[0]);
        alarm(7);
        const uint8_t address[] = {1, 1, 0, 0, 4, 0, 0, 1, 0, 0, 0, 0};
        const uint8_t registry[] = {1, 2, 0, 0, 1, 0, 0, 0, 0x20, 1, 0, 0x82};
        record(fd[1], address, sizeof(address));
        record(fd[1], registry, sizeof(registry));
        unsigned swaps = 0, images = 0;
        bool plate = false, covered = false, nextCover = false;
        for (;;) {
            uint8_t b[256];
            int len = int(read(fd[1], b, sizeof(b)));
            if (len == 1 && b[0] == 'X') break;
            assert(len >= 26);
            const unsigned method = le16(b + 10), h = be16(b + 24);
            uint8_t answer[30] = {1, 3, 0, 13, 0x20, 1, 0, 1, 0x82};
            put16(answer + 10, method);
            answer[25] = h;
            if (method == Link::Size) {
                assert(h == 5 || h == 6 || h == 16);
                answer[20] = 6;
                answer[27] = h == 16 ? 250 : 126;
                answer[29] = h == 16 ? 116 : 77;
                record(fd[1], answer, 30);
            } else if (method == Link::Image) {
                assert(covered && !plate && !c->mostShown);
                assert(h == 19 && b[30] == 0x83 && be16(b + 26) == 98 && be16(b + 28) == 27);
                if (b[31] == 1) ++images;
                answer[20] = 4;
                answer[27] = b[31];
                record(fd[1], answer, 28);
            } else if (method == Link::Erase) {
                nextCover = false;
            } else if (method == Link::Polygon) {
                nextCover = b[27] == 0 && b[29] == 4 && !be16(b + 30) && !be16(b + 32) &&
                            be16(b + 38) == 125 && be16(b + 40) == 76;
            } else if (method == Link::Show && h == 16) {
                assert(covered || !b[26]);
                plate = b[26] != 0;
                if (plate && images == 1) f.settings.layout = Output;
            } else if (method == Link::Swap) {
                ++swaps;
                covered = nextCover;
                assert(covered == (swaps % 2 == 1));
                if (swaps == 2) {
                    assert(images == 2 && plate && !c->posted);
                    f.settings.layout = MView;
                } else if (swaps == 4) {
                    assert(images == 3 && plate && c->posted);
                    f.settings.palette = true;
                } else if (swaps == 6) {
                    assert(!plate && f.settings.palette);
                    f.rpm = 761;
                }
            }
            c->publish(f, now());
            uint8_t result[12] = {1, 4};
            memcpy(result + 4, b + 16, 4);
            record(fd[1], result, sizeof(result));
            if (swaps == 6 && method == Link::Swap) {
                usleep(300000);
                assert(recv(fd[1], b, sizeof(b), MSG_DONTWAIT) < 0 && errno == EAGAIN);
                assert(c->mostShown == Channel::presentation(f, true));
                c->stopRequested = 1;
            }
        }
        assert(swaps == 6 && images == 3 && !plate);
        _exit(0);
    }
    close(fd[1]);
    volatile int stop = 0;
    Link l = {};
    l.fd = fd[0];
    l.channel = c;
    l.interrupted = &stop;
    l.output = F30Wa;
    assert(l.execute(input) == Cancelled);
    assert(write(fd[0], "X", 1) == 1);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd[0]);
    munmap(c, sizeof(*c));
    puts("PASS 6WA hidden plate swaps, superseded layout, calibration and no redundant RPM redraw");
}

void testCalibration() {
    Channel c = {};
    Link link = {};
    link.channel = &c;
    link.output = F30Wa;
    c.linkVerified = 1;
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    f.rpm = 714;
    wa::Picture pic = {}, normal = {}, reference = {};
    link.waWidth = 126;
    assert(link.drawDials(normal, f) && !link.calibrating);
    c.publish(f, 1000);
    Frame observed;
    assert(c.read(observed, 1000) && !observed.settings.palette);
    f.settings.palette = true;
    assert(!same(f, observed));
    c.publish(f, 1040);
    assert(c.read(observed, 1040) && observed.settings.palette);
    assert(link.drawDials(reference, observed) && link.calibrating);
    assert(reference.count == 27 && reference.shapes[0].ink == 9);
    assert(reference.shapes[0].points[2].x == 125 && reference.shapes[0].points[2].y == 76);
    c.display.waNative = true;
    assert(link.drawDials(reference, observed) && link.calibrating);
    assert(!reference.sameAs(normal) && reference.count == 26);
    // Fourteen digits (two for 10 and 11) followed by the raw colour cells.
    for (unsigned i = 0; i < reference.count; ++i) {
        const wa::Polygon& shape = reference.shapes[i];
        assert(shape.ink == (i < 14 ? 4 : i - 14));
        if (i >= 14) assert(shape.count == 4);
        for (unsigned j = 0; j < shape.count; ++j) {
            const wa::Point v = shape.points[j];
            assert(v.x >= 2 && v.x <= 115 && v.y >= 1 && v.y <= 65);
        }
    }
    for (unsigned width : {120u, 126u, 128u}) {
        link.waWidth = width;
        for (int color : {0, 1, 2}) {
            f.settings.color = color;
            f.settings.layout = MView;
            f.rpm += 20;
            assert(link.drawDials(pic, f) && pic.sameAs(reference));
        }
    }
    link.waWidth = 126;
    c.display.waNative = false;
    c.selfTest = 1;
    assert(link.drawDials(pic, observed) && !link.calibrating && pic.sameAs(normal));
    c.selfTest = 0;
    c.linkVerified = 0;
    assert(link.drawDials(pic, observed) && !link.calibrating);
    c.linkVerified = 1;
    for (Transport mode : {F11Wa, WbClassic, WbNbt}) {
        link.output = mode;
        assert(link.drawDials(pic, observed) && !link.calibrating);
    }
    link.output = F30Wa;
    observed.gear = 5;
    assert(link.drawDials(pic, observed) && !link.calibrating);
    puts("PASS parked colour chart, raw indices, accent independence and profile isolation");
}

// Two live changes must alternate hidden buffers without any bitmap writes.
// The peer also checks the full teardown, including a blank (zero RPM) overlay.
void testLayerTraffic(Transport profile, bool wide) {
    const bool nbt = profile == WbNbt;
    const unsigned first = nbt ? 31u : 5u, parent = nbt ? 23u : 1u;
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    assert(!fcntl(fd[0], F_SETFL, O_NONBLOCK));
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fd[0]);
        alarm(5);
        unsigned swaps = 0, steps = 0, styles = 0, clears = 0, polygons = 0, serial = 0;
        bool hidden = false;
        for (;;) {
            uint8_t b[256];
            int n = read(fd[1], b, sizeof(b));
            if (n == 1 && b[0] == 'X') break;
            assert(n >= 26 && b[9] == (nbt ? 2 : 0) && le32(b + 16) == ++serial);
            unsigned h = be16(b + 24);
            switch (le16(b + 10)) {
            case Link::Erase:
                assert(h == first || h == first + 1);
                ++clears;
                break;
            case Link::Pen:
                assert(n == 27 && b[26] == 1);
                break;
            case Link::Style:
                assert(n == 27 && b[26] == 3);
                ++styles;
                break;
            case Link::Color:
                assert((b[26] >= 2 && b[26] <= 4) || b[26] == 9);
                break;
            case Link::Polygon:
                assert(h == first + (steps && !swaps) && n == 30 + 4 * b[29]);
                for (unsigned j = 0; j < b[29]; ++j) {
                    assert(be16(b + 30 + 4 * j) < (wide ? (nbt ? 176 : 116) : (nbt ? 120 : 126)));
                    assert(be16(b + 32 + 4 * j) < (wide ? 116 : (nbt ? 72 : 77)));
                }
                ++polygons;
                break;
            case Link::Show:
                if (h == parent && !b[26])
                    hidden = true;
                else
                    assert(h == first || h == first + 1 || h == parent);
                break;
            case Link::Step:
                assert(b[27] == parent && !steps);
                ++steps;
                break;
            case Link::Swap:
                assert(n == 28 && h == first + swaps && be16(b + 26) == first + 1 - swaps);
                ++swaps;
                break;
            default:
                assert(false);
            }
            uint8_t ack[12] = {1, 4};
            memcpy(ack + 4, b + 16, 4);
            record(fd[1], ack, 12);
        }
        assert(swaps == 2 && steps == 1 && styles == 2 && clears == 5 && polygons > 0 && hidden);
        _exit(0);
    }
    close(fd[1]);
    volatile int stop = 0;
    Channel c = {};
    c.linkVerified = 1;
    c.gear = 3;
    Link l = {};
    l.output = profile;
    l.wide = wide;
    l.fd = fd[0];
    l.interrupted = &stop;
    l.channel = &c;
    l.node = 0x120;
    l.self = 0x100;
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    wa::Picture pic = {};
    for (int rpm : {0, 2800, 4700}) {
        f.rpm = rpm;
        f.gear = rpm == 0 ? 3 : rpm == 2800 ? 8 : 9;
        c.gear = f.gear;
        c.published = now();
        assert(wb::Overlay(pic, f).render());
        assert(!l.postOverlay(pic, f.gear) && c.posted);
    }
    c.stopRequested = 1;
    assert(!l.hide() && !l.frontIcon && !l.touched && !l.overlayPanel);
    assert(write(fd[0], "X", 1) == 1);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    close(fd[0]);
}

void testOverlay() {
    Frame f = emptyFrame(diesel());
    f.gear = 3;
    f.rpm = 2500;
    for (int layout : menuLayouts) {
        f.settings.layout = layout;
        Frame current = f;
        wa::Picture pic = {}, prev = {};
        for (int rpm = 0; rpm <= 16000; rpm += 20) {
            current.rpm = rpm;
            current.torque = rpm % 401 - 200;
            current.engine = rpm % 110;
            current.oil = Missing;
            assert(wb::sameBackground(current, f));
            assert(wb::Overlay(pic, current).render() && pic.count <= 32);
            for (unsigned i = 0; i < pic.count; ++i) {
                auto& poly = pic.shapes[i];
                assert(poly.count >= 3 && poly.count <= 40);
                for (unsigned j = 0; j < poly.count; ++j)
                    assert(poly.points[j].x < 120 && poly.points[j].y < 72);
            }
        }
        assert(wb::Overlay(prev, f).render());
        Frame change = f;
        for (int gear : {1, 4, 5, 6, 8, 12, 14}) {
            change.gear = gear;
            assert(wb::sameBackground(change, f));
            assert(wb::Overlay(pic, change).render() && !pic.sameAs(prev));
        }
        change.gear = f.gear;
        change.rpm = 4650;
        assert(wb::Overlay(pic, change).render() && !pic.sameAs(prev));
        change.settings.brightness = 60;
        assert(!wb::sameBackground(change, f));
    }
    f.settings.layout = GMeter;
    f.lateral = 0;
    f.longitudinal = 0;
    Frame turn = f;
    turn.lateral = -1300;
    assert(wb::sameBackground(f, turn));
    turn.longitudinal = Missing;
    assert(!wb::sameBackground(f, turn));
    puts("PASS six 6WB overlays, RPM sweep, bounded shapes and stationary artwork reuse");
}

void testInterruptedSwap() {
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    assert(!fcntl(fd[0], F_SETFL, O_NONBLOCK));
    Channel c = {};
    c.gear = 3;
    c.published = now();
    c.posted = c.linkVerified = 1;
    volatile int stop = 0;
    Link l = {};
    l.fd = fd[0];
    l.self = 0x100;
    l.node = 0x120;
    l.interrupted = &stop;
    l.channel = &c;
    l.output = WbNbt;
    l.visible = 3;
    l.panel = true;
    c.mostPause = Uncertain;
    assert(l.poll() == Link::Paused && !l.discardFrame());
    assert(l.panel && l.visible == 3 && !l.displaced && l.restartFrame);
    uint8_t b[32];
    assert(recv(fd[1], b, sizeof(b), MSG_DONTWAIT) < 0 && errno == EAGAIN);
    c.mostPause = Clear;
    assert(l.poll() == Link::Paused);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fd[0]);
        alarm(3);
        for (int h : {38, 44, 45}) {
            assert(read(fd[1], b, sizeof(b)) == 27);
            assert(le16(b + 10) == Link::Show && b[25] == h && !b[26]);
            uint8_t result[12] = {1, 4};
            memcpy(result + 4, b + 16, 4);
            record(fd[1], result, sizeof(result));
        }
        assert(read(fd[1], b, sizeof(b)) == 1 && b[0] == 'X');
        _exit(0);
    }
    close(fd[1]);
    assert(!l.discardFrame() && !l.panel && !l.visible && !l.restartFrame);
    assert(write(fd[0], "X", 1) == 1);
    assert(c.posted); // a late gap must never re-arm the startup timeout
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    close(fd[0]);
}

void testManualWaLimits() {
    Channel c = {};
    Link l = {};
    l.output = F30Wa;
    l.channel = &c;
    l.registryLocked = true;
    l.node = 0x120;
    l.self = 0x100;
    l.waWidth = 120;
    // The profile is published only after the terminal checks and a
    // final poll. A default width or a selected transport alone is insufficient.
    assert(!l.readyToDraw());
    c.mostProfile = F30Wa;
    assert(l.readyToDraw() && !c.linkVerified);
    c.selfTest = 1;
    assert(!l.readyToDraw() && l.show(1, true) == TestInterrupted);
    c.selfTest = 0;
    l.automatic = true;
    assert(!l.readyToDraw());
    l.automatic = false;
    l.waWidth = 126;
    assert(!l.readyToDraw());
    l.waWidth = 120;
    for (Transport output : {WbNbt, WbClassic, Auto, F11Wa}) {
        l.output = output;
        assert(!l.readyToDraw());
    }
    l.output = F30Wa;
    uint8_t packet[30] = {1, 3, 0, 13, 0x20, 1, 0, 1, 0x82, 0, 4, 12};
    packet[20] = 6;
    packet[25] = 5;
    packet[27] = 120;
    packet[29] = 72;
    Link::Request q = {Link::Size, 6, 0, true, false};
    // A reply for the wrong buffer, an unknown operation, and a late
    // refusal all rule out a silent terminal.
    assert(l.receive(packet, 30, &q) == MostRejected && !q.answered);
    packet[25] = 6;
    packet[3] = 12;
    assert(l.receive(packet, 30, &q) == MostRejected && !q.answered);
    packet[3] = 15;
    assert(l.receive(packet, 30, 0) == SizeRefused);
    packet[3] = 13;
    assert(l.receive(packet, 30, 0) == MostRejected);
    assert(!l.receive(packet, 30, &q) && q.answered);
    puts("PASS manual 6WA drawing guard and late, unexpected and refused size replies");
}

void testGuidanceRoute() {
    // Received while BMW switches the same compact picture between destinations.
    const uint8_t registry[] = {1, 2, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0x82};
    uint8_t notice[30] = {1, 3, 0, 2, 1, 1, 0x21, 0x20, 0x52, 0, 0xff, 12};
    notice[20] = 6;
    const uint8_t cluster[] = {1, 0, 160, 0, 226, 2}, hud[] = {1, 0, 94, 0, 184, 3};
    Channel c = {};
    c.gear = 3;
    c.mostProfile = F30Wa;
    c.linkVerified = c.posted = 1;
    volatile int stop = 0;
    Link link = {};
    link.output = F30Wa;
    link.channel = &c;
    link.interrupted = &stop;
    link.self = 0x100;
    link.node = 0x101;
    link.registryLocked = true;
    link.waWidth = 120;
    link.panel = true;
    link.visible = link.touched = 1;
    Observer observer = {};
    observer.receive(registry, sizeof(registry));
    memcpy(notice + 24, cluster, 6);
    notice[4] = 2;
    assert(!link.receive(notice, 30, 0) && !link.remeasure);
    notice[4] = 1;
    notice[3] = 12; // navigation response is not a change from the cluster
    assert(!link.receive(notice, 30, 0) && !link.remeasure);
    notice[3] = 2;
    observer.receive(notice, 30);
    assert(observer.last == Instruments);
    assert(!link.receive(notice, 30, 0) && link.route == Instruments && link.remeasure);
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    assert(!fcntl(fd[0], F_SETFL, O_NONBLOCK));
    link.fd = fd[0];
    c.published = now();
    assert(link.show(1, true) == Link::Recheck);
    // During the handoff the renderer must not clear, show or draw on the cluster.
    memcpy(notice + 24, hud, 6);
    observer.receive(notice, 30);
    assert(observer.last == Windshield);
    assert(!link.receive(notice, 30, 0) && link.route == Windshield);
    link.routeChanged = now() - 600;
    for (int i = 0; i < 25; ++i) assert(!link.receive(notice, 30, 0));
    assert(now() - link.routeChanged >= 500);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        alarm(5);
        close(fd[0]);
        for (int i = 5; i <= 6; ++i) {
            uint8_t b[256];
            assert(read(fd[1], b, sizeof(b)) == 26 && le16(b + 10) == Link::Size && b[25] == i);
            uint8_t result[12] = {1, 4};
            memcpy(result + 4, b + 16, 4);
            record(fd[1], result, sizeof(result));
            uint8_t answer[30] = {1, 3, 0, 13, 1, 1, 0, 1, 0x82, 0, 4, 12};
            answer[20] = 6;
            answer[25] = i;
            answer[27] = 126;
            answer[29] = 77;
            record(fd[1], answer, sizeof(answer));
        }
        uint8_t end[256];
        assert(read(fd[1], end, sizeof(end)) == 1 && end[0] == 'X');
        _exit(0);
    }
    close(fd[1]);
    assert(!link.refreshRoute(Link::Recheck));
    assert(link.rechecks == 1 && link.waWidth == 126 && c.linkVerified && !c.posted);
    assert(!link.visible && !link.panel && !link.touched && link.readyToDraw());
    assert(write(fd[0], "X", 1) == 1);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    close(fd[0]);
    uint8_t swap[28] = {1, 3, 0, 13, 1, 1, 0, 1, 0x82, 0, 14, 2};
    swap[20] = 4;
    swap[25] = 6;
    swap[27] = 5;
    observer.receive(swap, sizeof(swap));
    assert(observer.swaps == 1);
    assert(!link.receive(swap, 28, 0) && link.swapsConfirmed == 1);
    swap[4] = 2;
    observer.receive(swap, sizeof(swap));
    assert(observer.swaps == 1);
    assert(!link.receive(swap, 28, 0) && link.swapsConfirmed == 1);
    puts("PASS 6WA routing change, duplicate suppression, paired remeasurement and passive observation");
}

// A competing writer or a lost link can first become visible while
// waiting for the result of the first hide request on a live release.
void testCleanupTakeover(bool hybrid, int expected) {
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fd[0]);
        alarm(3);
        uint8_t b[256];
        assert(read(fd[1], b, sizeof(b)) == 27);
        assert(le16(b + 10) == Link::Show && be16(b + 24) == (hybrid ? 16 : 1) && !b[26]);
        if (expected == MostBusy) {
            uint8_t other[27] = {1, 3, 0, 6, 0x33, 1, 0x20, 1, 0x82};
            put16(other + 10, Link::Show);
            other[20] = 3;
            other[25] = 5;
            other[26] = 1;
            record(fd[1], other, sizeof(other));
        } else {
            const uint8_t detached[12] = {1, 1};
            record(fd[1], detached, sizeof(detached));
        }
        // No subsequent hide or erase may reach a successor.
        assert(read(fd[1], b, sizeof(b)) == 1 && b[0] == 'X');
        _exit(0);
    }
    close(fd[1]);
    // Resume at the cancellation check with both icon buffers in use.
    Channel c = {};
    c.display.waBitmap = hybrid;
    c.linkVerified = c.posted = c.stopRequested = 1;
    volatile int stop = 0;
    Link l = {};
    l.fd = fd[0];
    l.channel = &c;
    l.interrupted = &stop;
    l.output = F30Wa;
    l.self = 0x100;
    l.node = 0x120;
    l.panel = true;
    l.touched = 3;
    l.waPanel = l.waImage = hybrid;
    int result = l.execute(input);
    assert(write(fd[0], "X", 1) == 1);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    close(fd[0]);
    assert(l.displaced && result == expected);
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
    assert(l.receive(reply, 30, &q) == SizeRefused);
    reply[3] = 6;
    reply[10] = 5;
    put16(reply + 6, 0x120);
    put16(reply + 4, 0x101);
    assert(l.receive(reply, 30, &q) == MostBusy);
    reply[9] = 2;
    assert(!l.receive(reply, 30, &q)); // another instance
    reply[9] = 0;
    put16(reply + 6, 0x121);
    assert(!l.receive(reply, 30, &q)); // unrelated terminal
    put16(reply + 6, 0xffff);
    assert(l.receive(reply, 30, &q) == MostBusy); // broadcast
    put16(reply + 6, 0x120);
    put16(reply + 10, Link::Show);
    reply[20] = 3;
    reply[26] = 0;
    assert(!l.receive(reply, 27, 0)); // old release before detection
    l.serial = 1;
    assert(l.receive(reply, 27, 0) == MostBusy); // active session
    Channel c = {};
    l.channel = &c;
    c.selfTest = 1;
    c.linkVerified = 1;
    assert(l.show(1, true) == TestInterrupted);
    c.selfTest = 0;
    c.gear = 3;
    c.published = now();
    volatile int stop = 0;
    l.interrupted = &stop;
    int fd[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, fd));
    assert(!fcntl(fd[0], F_SETFL, O_NONBLOCK));
    l.fd = fd[0];
    for (int gear = 0; gear <= 15; ++gear) {
        c.gear = gear;
        c.selfTest = 0;
        assert(l.poll() == (gear == 1 || (gear >= 3 && gear <= 14) ? 0 : StaleChannel));
        c.selfTest = 1;
        assert(l.poll() == (gear == 3 ? 0 : StaleChannel));
    }
    c.selfTest = 0;
    c.gear = 3;
    c.palette = 1;
    l.calibrating = true;
    assert(!l.poll());
    c.palette = 0;
    assert(l.poll() == Link::Paused && !l.discardFrame() && !l.calibrating);
    l.calibrating = true;
    c.palette = 1;
    c.gear = 5;
    assert(l.poll() == Link::Paused && !l.discardFrame() && !l.calibrating);
    c.gear = 8;
    const uint8_t swap[] = {0, 5, 0, 6};
    assert(l.send(Link::Swap, swap, sizeof(swap), false, 7) == Link::Shifted);
    assert(l.show(5, true, false, 7) == Link::Shifted);
    assert(!l.visible && !c.posted);
    c.mostPause = DataGap;
    assert(l.poll(&q) == 0 && l.restartFrame);
    c.mostPause = Clear;
    assert(l.show(1, true) == Link::Paused); // cannot commit a partial frame after recovery
    assert(!l.panel);
    c.mostPause = Uncertain;
    l.panel = true;
    assert(l.hide() == MostBusy && l.displaced);
    uint8_t buf[64];
    assert(recv(fd[1], buf, sizeof(buf), MSG_DONTWAIT) < 0 && errno == EAGAIN);
    close(fd[0]);
    close(fd[1]);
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
    testF30NativeDials();
    testF30Palette();
    testCalibration();
    testDialReadability();
    testLayerIsolation();
    testWarningLamps();
    testBitmapChoice();
    testBitmapChartHold();
    for (bool hybrid : {false, true}) {
        testCleanupTakeover(hybrid, MostBusy);
        testCleanupTakeover(hybrid, MostLost);
    }
    testFaults();
    testManualWaLimits();
    testInterruptedSwap();
    testDetection();
    testLink(F30Wa);
    testLink(F11Wa);
    testGuidanceRoute();
    for (Transport profile : {WbNbt, WbClassic}) {
        assert(encode32(picture, input, profile == WbNbt));
        testLink(profile);
    }
    profiles();
    testOverlay();
    for (Transport p : {WbNbt, WbClassic})
        for (bool wide : {true, false}) testLayerTraffic(p, wide);
    puts("PASS F-series 6WA and 6WB pixels, vector swaps, segment ACKs, handoff and cleanup");
}
