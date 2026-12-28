#include "render.hpp"
#include "art.hpp"
#include <string.h>

namespace sport {
namespace {
struct Color {
    uint8_t r, g, b;
};
const Color white = {246, 250, 251}, ice = {174, 211, 223}, slate = {63, 88, 102}, amber = {251, 186, 53},
            red = {244, 67, 76}, darkAmber = {156, 110, 37}, darkRed = {161, 61, 71}, dim = {63, 88, 102},
            silver = {174, 211, 223};
const Color palette[] = {ice, white, amber};
int minInt(int a, int b) {
    return a < b ? a : b;
}
int maxInt(int a, int b) {
    return a > b ? a : b;
}

// All geometry is in the active 522 x 313 area, before the G30 resampler.
struct Gauge {
    uint8_t* pixels;
    const Frame& frame;
    const Scale& scale;
    Color accent;
    int rpm;
    const Glyph& gear;
    bool background;

    Gauge(uint8_t* dst, const Frame& f, bool fixed)
        : pixels(dst), frame(f), scale(f.settings.scale), accent(palette[f.settings.color]),
          rpm(maxInt(0, minInt(f.rpm, scale.maximum))),
          gear(gearGlyph(gearLetter(f.gear), f.settings.layout)), background(fixed) {}

    static const Glyph& gearGlyph(char c, int layout) {
        const Glyph* atlas = layout == Afterburner ? flightGears : layout == MView ? mGears : gears;
        if (c >= '1' && c <= '8') return atlas[c - '0'];
        return atlas[c == 'N' ? 10 : c == 'R' ? 11 : c == 'P' ? 12 : 13];
    }
    void point(int x, int y, Color c, int alpha = 255) {
        if (unsigned(x) >= Active || unsigned(y) >= Height || !alpha) return;
        uint8_t* p = pixels + (y * Width + Left + x) * 4;
        p[0] = (c.b * alpha + p[0] * (255 - alpha)) / 255;
        p[1] = (c.g * alpha + p[1] * (255 - alpha)) / 255;
        p[2] = (c.r * alpha + p[2] * (255 - alpha)) / 255;
        p[3] = 255;
    }
    void bar(int x, int y, int w, int h, Color c) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) point(x + i, y + j, c);
    }
    void stroke(int x, int y, int x2, int y2, int width, Color c) {
        int dx = x2 - x, dy = y2 - y;
        int n = maxInt(maxInt(dx, -dx), maxInt(dy, -dy));
        if (!n) return;
        for (int i = 0; i <= n; ++i)
            bar(x + dx * i / n - width / 2, y + dy * i / n - width / 2, width, width, c);
    }
    void radial(int cx, int cy, int angle, int r1, int r2, int width, Color c) {
        int dx = polar[angle][0], dy = polar[angle][1];
        stroke(cx + dx * r1 / 1024, cy + dy * r1 / 1024, cx + dx * r2 / 1024, cy + dy * r2 / 1024, width,
               c);
    }
    void glyph(const Glyph& g, int x, int baseline, Color c) {
        for (int y = 0; y < g.h; ++y)
            for (int i = 0; i < g.w; ++i)
                point(x + i, baseline + g.top + y, c, glyphInk[g.offset + y * g.w + i]);
    }
    void text(const char* label, int center, int baseline, Color c, bool large = false) {
        const char* chars = large ? "0123456789-" : alphabet;
        const Glyph* atlas = large ? numbers : small;
        int gap = large ? 5 : 3, width = 0;
        for (const char* p = label; *p; ++p) {
            const char* pos = strchr(chars, *p);
            width += pos ? atlas[pos - chars].w + gap : 9;
        }
        int x = center - (width - gap) / 2;
        for (const char* p = label; *p; ++p) {
            const char* pos = strchr(chars, *p);
            if (!pos) {
                x += 9;
                continue;
            }
            const Glyph& g = atlas[pos - chars];
            glyph(g, x, baseline, c);
            x += g.w + gap;
        }
    }
    void number(int n, int center, int baseline, Color c, bool large = true) {
        char label[16];
        if (n == Missing)
            strcpy(label, "-");
        else
            snprintf(label, sizeof(label), "%d", n);
        text(label, center, baseline, c, large);
    }
    Color band(int position) const {
        if (position >= scale.red) return red;
        if (position >= scale.red - 500) return amber;
        return accent;
    }
    Color lamp(int pos) const {
        if (pos >= scale.red) return rpm >= pos ? red : darkRed;
        if (rpm >= pos && rpm > 0) return frame.settings.color == 1 ? white : amber;
        return pos >= scale.red - 500 ? darkAmber : dim;
    }
    void classic() {
        for (unsigned i = 0; i < sizeof(track) / sizeof(track[0]); ++i) {
            const TrackPoint& p = track[i];
            int pos = (int(p.along) * scale.maximum + 127) / 255;
            bool warning = pos >= scale.red;
            bool lit = rpm > 0 && rpm >= pos;
            Color c;
            switch (p.layer) {
            case Rail:
                c = white;
                break;
            case Band:
                c = warning                  ? red
                    : pos >= scale.red - 500 ? amber
                    : lit                    ? (frame.settings.color ? accent : ice)
                                             : slate;
                break;
            case Outline:
                c = warning ? darkRed : darkAmber;
                break;
            default:
                if (!lit) continue;
                c = warning ? red : amber;
            }
            point(p.x, p.y, c, p.alpha);
        }
        if (!background) glyph(gear, (Active - gear.w) / 2, 253, white);
    }
    // A graduated ramp with a continuous edge and a moving white index.
    void sprint() {
        for (int i = 0; i < 30; ++i) {
            int height = 20 + 60 * i / 29;
            int x = 30 + i * 15;
            Color c = lamp((2 * i + 1) * scale.maximum / 60);
            for (int j = 0; j < height; ++j) bar(x + j / 3, 136 - j, 12, 1, c);
        }
        bar(28, 146, 453, 3, slate);
        int edge = 450 * rpm / scale.maximum;
        bar(28, 146, edge, 4, band(rpm));
        if (frame.rpm != Missing) bar(28 + edge, 140, 5, 16, white);
        for (int i = 0; i <= 6; ++i) bar(28 + i * 75, 155, 3, 9, silver);
        if (!background) glyph(gear, 78 - gear.w / 2, 265, white);
        stroke(151, 192, 132, 260, 3, dim);
        number(frame.rpm, 281, 253, white);
        text("RPM", 422, 251, accent);
    }
    void disc(int x, int y, int radius, Color color) {
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
                if (dx * dx + dy * dy <= radius * radius) point(x + dx, y + dy, color);
    }
    void ring(int cx, int cy, int radius, int width, Color color) {
        for (int angle = 0; angle <= 720; ++angle) {
            int sign = angle > 480 ? -1 : 1;
            const short* v = polar[angle > 480 ? angle - 360 : angle];
            bar(cx + sign * v[0] * radius / 1024 - width / 2, cy + sign * v[1] * radius / 1024 - width / 2,
                width, width, color);
        }
    }
    void meter() {
        const int cx = 143, cy = 150;
        bool lateral = frame.lateral != Missing, longitudinal = frame.longitudinal != Missing;
        int x = lateral ? frame.lateral : 0, y = longitudinal ? frame.longitudinal : 0;
        int square = x * x + y * y, magnitude = 0;
        for (int bit = 8192; bit; bit >>= 1) {
            int n = magnitude + bit;
            if (n * n <= square) magnitude = n;
        }
        ring(cx, cy, 108, 4, silver);
        ring(cx, cy, meterOffset(981, 981), 3, dim);
        ring(cx, cy, meterOffset(490, 490), 3, dim);
        for (int i = 0; i < 36; ++i) {
            int a = i * 20;
            int sign = a > 480 ? -1 : 1;
            radial(cx, cy, a > 480 ? a - 360 : a, sign * 111, sign * (i % 9 ? 116 : 123), i % 9 ? 2 : 5,
                   accent);
        }
        bar(cx - 108, cy - 1, 217, 3, lateral ? silver : dim);
        bar(cx - 1, cy - 108, 3, 217, longitudinal ? silver : dim);
        if (!background && (lateral || longitudinal)) {
            int px = cx + meterOffset(x, magnitude), py = cy + meterOffset(y, magnitude);
            stroke(cx, cy, px, py, 4, amber);
            disc(px, py, 16, amber);
            disc(px, py, 10, white);
            int g = (magnitude * 1000 + 4903) / 9807;
            number(g / 100, 317, 110, white);
            disc(343, 106, 4, white);
            glyph(numbers[(g / 10) % 10], 355, 110, white);
            glyph(numbers[g % 10], 390, 110, white);
        } else if (!background)
            text("-", 361, 110, silver, true);
        text("G", 457, 109, accent);
        if (lateral != longitudinal) text(lateral ? "LAT" : "LON", 452, 66, silver);
        for (int i = 0; i < 22; ++i) bar(289 + 9 * i, 137, 7, 10, lamp((2 * i + 1) * scale.maximum / 44));
        if (!background) glyph(gear, 328 - gear.w / 2, 261, white);
        if (!background) number(frame.rpm, 434, 213, band(rpm), false);
        text("RPM", 434, background ? 278 : 248, silver);
    }
    void ribbon(int y) {
        for (int i = 0; i < 36; ++i) {
            int pos = (2 * i + 1) * scale.maximum / 72;
            int h = i % 6 == 0 ? 23 : 15;
            bar(29 + i * 13, y - h, 10, h, lamp(pos));
        }
        bar(29, y + 7, 466, 2, dim);
        bar(29, y + 7, 466 * rpm / scale.maximum, 3, band(rpm));
    }
    void output() {
        ribbon(65);
        int kw = Missing;
        if (frame.torque != Missing && frame.rpm != Missing) {
            int product = frame.torque * frame.rpm;
            kw = (product + (product < 0 ? -4775 : 4775)) / 9550;
        }
        text("TORQUE", 102, 126, accent);
        text("POWER", 420, 126, accent);
        if (!background) number(frame.torque, 102, 198, white);
        if (!background) number(kw, 420, 198, white);
        text("Nm", 102, 238, silver);
        text("EST kW", 420, 238, silver);
        stroke(189, 102, 208, 215, 3, dim);
        stroke(333, 102, 314, 215, 3, dim);
        if (!background) glyph(gear, 261 - gear.w / 2, 203, white);
        if (!background) number(frame.rpm, 224, 269, band(rpm), false);
        text("RPM", 318, background ? 284 : 269, silver);
    }
    void degrees(int cx, int value, const char* name) {
        text(name, cx, 123, accent);
        if (!background) number(value, cx - 20, 195, white);
        ring(cx + 40, 158, 5, 3, silver);
        text("C", cx + 59, 180, silver);
    }
    void warmup() {
        // The two flanking readings have explicit Celsius units. The top
        // ribbon follows RPM, including when either temperature is missing.
        ribbon(64);
        degrees(101, frame.oil, "OIL");
        degrees(419, frame.engine, "ENGINE");
        for (int side = -1; side <= 1; side += 2) {
            stroke(261 + side * 196, 222, 261 + side * 96, 222, 3, dim);
            stroke(261 + side * 96, 222, 261 + side * 68, 193, 3, silver);
            stroke(261 + side * 68, 193, 261 + side * 68, 110, 3, dim);
        }
        if (!background) glyph(gear, 261 - gear.w / 2, 201, white);
        if (!background) number(frame.rpm, 224, 266, band(rpm), false);
        text("RPM", 318, background ? 284 : 266, silver);
    }
    void shift() {
        // Two banks sweep toward each other. Each lamp lights as a unit.
        // The thin inner rail gives a continuous reading between steps.
        for (int side = -1; side <= 1; side += 2) {
            for (int d = 0; d < 231; ++d) {
                int x = 261 + side * (d + 5);
                int y = 43 + d * d / 860;
                int position = scale.maximum * (230 - d) / 230;
                int h = 34 - d / 16;
                if (d % 21 < 18) {
                    Color c = lamp((21 - (d / 21) * 2) * scale.maximum / 22);
                    for (int j = 0; j < h; ++j) point(x + side * j / 4, y + j, c);
                }
                bar(x, y + h + 8, 1, 4, white);
                bar(x, y + h + 17, 1, 8, position <= rpm && rpm ? band(position) : dim);
            }
        }
        if (!background) glyph(gear, 261 - gear.w / 2, 221, white);
        for (int i = 0; i < 3; ++i) {
            Color c = rpm >= scale.red ? red : rpm >= scale.red - 500 ? amber : i == 0 ? accent : dim;
            int x = 159 - 23 * i;
            for (int side = -1; side <= 1; side += 2) {
                int base = 261 + side * (261 - x);
                stroke(base, 161, base - side * 18, 180, 7, c);
                stroke(base - side * 18, 180, base, 199, 7, c);
            }
        }
        if (!background) number(frame.rpm, 220, 267, band(rpm), false);
        text("RPM", 316, background ? 284 : 267, silver);
    }

    // Keep at most eight numbered intervals on the glass. The RPM digits show the full reading.
    int tickStep() const { return scale.maximum > 8000 ? 500 : 250; }

    // Fixed digit positions keep the last RPM digit in place across changes of magnitude.
    void rpmDigits(const Glyph* font, int right, int baseline, int advance, Color color) {
        int n = frame.rpm;
        if (n < 0) {
            glyph(font[10], right - advance, baseline, color);
            return;
        }
        do {
            right -= advance;
            glyph(font[n % 10], right, baseline, color);
            n /= 10;
        } while (n);
    }

    void afterburner() {
        const Color mint = {172, 255, 201}, green = {60, 248, 125}, dimGreen = {30, 104, 64};
        const Color sweep = rpm >= scale.red ? red : rpm >= scale.red - 500 ? amber : green;
        // A 92-degree sector centered at twelve o'clock. Only the band sweeps.
        const int cx = 261, cy = 354, start = 148, travel = 184;
        for (unsigned i = 0; i < sizeof(flightTrack) / sizeof(flightTrack[0]); ++i) {
            const TrackPoint& p = flightTrack[i];
            int pos = (int(p.along) * scale.maximum + 127) / 255;
            bool limit = pos >= scale.red;
            Color c = limit ? darkAmber : dimGreen;
            if (p.layer == Rail)
                c = limit ? amber : green;
            else if (rpm && rpm >= pos)
                c = sweep;
            point(p.x, p.y, c, p.alpha);
        }
        const int step = tickStep();
        for (int n = 0; n <= scale.maximum; n += step) {
            int a = start + (travel * n + scale.maximum / 2) / scale.maximum;
            bool major = n % (4 * step) == 0;
            int radius = major ? 286 : n % (2 * step) ? 296 : 292;
            radial(cx, cy, a, radius, 301, major ? 4 : 3, major ? mint : green);
            if (major) {
                int r = n >= 10000 ? 258 : 263;
                number(n / 1000, cx + polar[a][0] * r / 1024, cy + polar[a][1] * r / 1024 + 12, mint,
                       false);
            }
        }
        if (frame.rpm != Missing) {
            int mark = start + (travel * rpm + scale.maximum / 2) / scale.maximum;
            // Rotate the triangle in the local radial/tangential coordinate system.
            const short* v = polar[mark];
            int x = cx + v[0] * 335 / 1024, y = cy + v[1] * 335 / 1024;
            for (int dy = -18; dy <= 18; ++dy) {
                for (int dx = -18; dx <= 18; ++dx) {
                    int r = dx * v[0] + dy * v[1];
                    int side = dx * v[1] - dy * v[0];
                    int edge = minInt(9 * 1024 - r, (r + 10 * 1024) * 2 / 3 - maxInt(side, -side));
                    if (edge > 0) point(x + dx, y + dy, mint, minInt(255, edge / 4));
                }
            }
        }
        // Fixed flight-director wings. The moving index stays outside the scale.
        for (int s = -1; s <= 1; s += 2) {
            stroke(cx + 58 * s, 169, cx + 97 * s, 169, 4, green);
            stroke(cx + 97 * s, 169, cx + 131 * s, 203, 4, green);
            stroke(cx + 131 * s, 203, cx + 222 * s, 203, 4, green);
            stroke(cx + 222 * s, 203, cx + 222 * s, 190, 4, green);
        }
        if (!background) glyph(gear, (Active - gear.w) / 2, 218, mint);
        rpmDigits(flightNumbers, 302, 272, 39, mint);
        text("RPM", 343, 268, green);
    }

    enum { DialSpan = sizeof(mLabels) / sizeof(mLabels[0]) - 1 };
    int dialPosition(int value) const { return (value * DialSpan + scale.maximum / 2) / scale.maximum; }

    void mView() {
        const Color frost = {197, 211, 217}, grey = {92, 100, 107}, line = {35, 40, 43};
        const Color yellow = {255, 202, 44}, scarlet = {248, 48, 62};
        // The live index, ticks and labels all measure distance along the curved rail.
        // Build the notch widths once per tick, keeping division out of the pixel loop.
        const int mark = dialPosition(rpm);
        const int caution = dialPosition(scale.red - 500), limit = dialPosition(scale.red);
        uint8_t notches[DialSpan + 1] = {};
        for (int n = 0; n <= scale.maximum; n += 1000) {
            int tick = dialPosition(n);
            for (int i = maxInt(0, tick - 5); i <= minInt(DialSpan, tick + 5); ++i)
                notches[i] = i >= tick - 2 && i <= tick + 2 ? 2 : 1;
        }
        for (unsigned i = 0; i < sizeof(mDial) / sizeof(mDial[0]); ++i) {
            const DialPoint& p = mDial[i];
            int notch = notches[p.along];
            int depth = p.depth;
            Color c = rpm && p.along <= mark ? frost : grey;
            if (p.along >= caution && depth >= 7 && depth <= 14) c = p.along >= limit ? scarlet : yellow;
            if (depth <= 4) c = white;
            if (depth >= 5 && depth <= 15 && notch) c = line;
            if (depth <= 13 && notch == 2) c = white;
            if (frame.rpm != Missing && depth >= 5) {
                int gap = maxInt(p.along - mark, mark - p.along);
                if (gap <= 5) c = gap <= 3 ? scarlet : line;
            }
            point(p.x, p.y, c, p.alpha);
        }
        int interval = scale.maximum < 4000 ? 1000 : 2000;
        for (int n = 0; n <= scale.maximum; n += interval) {
            const short* label = mLabels[dialPosition(n)];
            int value = n / 1000;
            int x = label[0], y = label[1] + 11;
            if (value >= 10) {
                x = minInt(x, 487);
                glyph(mNumbers[1], x - 30, y, white);
                glyph(mNumbers[value % 10], x - 3, y, white);
            } else {
                glyph(mNumbers[value], x - 15, y, white);
            }
        }

        // Six amber slashes followed by the red bank with a wide end lamp.
        for (int i = 0; i < 9; ++i) {
            int w = i == 8 ? 52 : 27;
            bool redLamp = i >= 6;
            bool on = rpm >= (redLamp ? scale.red : scale.red - 500 + i * 500 / 6);
            Color c = redLamp ? scarlet : yellow;
            for (int j = 0; j < 26; ++j) {
                int x = 155 + 33 * i + j;
                int y = 62 - j;
                if (on || j < 3 || j >= 23) {
                    bar(x, y, w, 1, c);
                } else {
                    bar(x, y, 4, 1, c);
                    bar(x + w - 4, y, 4, 1, c);
                }
            }
        }
        if (!background) glyph(gear, 146 - gear.w / 2, 263, white);
    }
};
} // namespace
void draw(uint8_t* dst, const Frame& f, bool background) {
    memset(dst, 0, Width * Height * 4);
    if (!valid(f.settings)) return;
    Gauge g(dst, f, background);
    switch (f.settings.layout) {
    case Classic:
        g.classic();
        break;
    case Sprint:
        g.sprint();
        break;
    case GMeter:
        g.meter();
        break;
    case Output:
        g.output();
        break;
    case Warmup:
        g.warmup();
        break;
    case Shift:
        g.shift();
        break;
    case Afterburner:
        g.afterburner();
        break;
    case MView:
        g.mView();
        break;
    }
    if (f.settings.brightness != 100) {
        for (int i = 0; i < Width * Height * 4; i += 4)
            for (int j = 0; j < 3; ++j) dst[i + j] = uint8_t(dst[i + j] * f.settings.brightness / 100);
    }
}
} // namespace sport
