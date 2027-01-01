// F30 6WA: one RGB555 plate per layout on picture 19. Only the moving
// overlay is sent to alternating icons 5/6. All coordinates below are
// local to a 126 x 77 icon, including on the offset windshield.
#pragma once
#include "wa_126.hpp"
#include "rle32.hpp"

namespace sport {
namespace wa {
struct ColourDial : Dial126 {
    enum { Stride = 128, Pixels = Stride * Height };
    // These are two explicit fits, not a way to infer optics from C04.
    // The F30 photos match a bitmap displaced left 6 and up 5 and a
    // transparent clear pixel. The bench uses a transparent black fill.
    static int originX(bool native) { return native ? 92 : 98; }
    static int originY(bool native) { return native ? 22 : 27; }
    static Ink bright() { return Ink(6); }
    const bool native;
    Ink cover() const { return native ? Ink(1) : Ink(9); }
    ColourDial(Picture& p, const Frame& data, bool nativeFit = false)
        : Dial126(p, data), native(nativeFit) {
        accent = data.settings.color == 2 ? Ink(11) : bright();
    }
    // A single path must fit one MOST polygon. Fail the complete frame
    // instead of truncating an overlong contour.
    struct Path {
        Point v[MaxPoints];
        unsigned n;
        void push(Point a) {
            if (n < MaxPoints) v[n] = a;
            ++n;
        }
        void finish(Picture& p, Ink ink) { p.add(ink, v, n); }
    };
    static Point pos(double x, double y) {
        return at(clamp(int(x + .5), 0, Width - 1), clamp(int(y + .5), 0, Height - 1));
    }
    static Point polarPoint(double f, double r) {
        double a = (f - .5) * 1.092576;
        return pos(59 + r * sin(a), 114 - r * cos(a));
    }
    // G30 dial distance in the original 500 units, including the 40 degree bend.
    static Point mpoint(double s, double depth) {
        const double angle = .6981317008;
        double a = (156 - s) / 84;
        a = a < 0 ? 0 : a > angle ? angle : a;
        double pre = s - (156 - 84 * angle);
        if (pre > 0) pre = 0;
        return pos(33 + .24 * ((s > 156 ? s - 156 : 0) + pre * cos(angle) - (84 - depth) * sin(a)),
                   12 + .24 * (84 - pre * sin(angle) - (84 - depth) * cos(a)));
    }
    int mpos(int v) const { return (v * 500 + maximum / 2) / maximum; }
    // A solid RGB lamp lives on the static plate. Cover just the centres
    // of inactive lamps. Join the cutouts along the upper edge, then use
    // the transparent ink to expose that edge again, including the gaps.
    // Two polygons suffice even with all nine lamps off.
    void lamps(bool m) {
        const int count = m ? MLamps : ClassicLamps;
        int on = 0;
        while (on < count && shiftLightOn(on)) ++on;
        if (on == count) return;
        const Ink clear = native ? Ink(9) : Ink(1);
        Path mask = {};
        if (m) {
            for (int i = on; i < MLamps; ++i) {
                int a = 42 + i * 8 + 1;
                int b = a + (i == MLamps - 1 ? 8 : 2);
                mask.push(at(a - 2, 2));
                mask.push(at(a - 6, 6));
                mask.push(at(b - 6, 6));
                mask.push(at(b - 2, 2));
            }
            mask.finish(pic, cover());
            box(clear, 32, 1, 86, 2);
            return;
        }
        // The arc needs a return edge following its curvature, otherwise
        // the closing chord would cut through the lower RPM gauge.
        static_assert(5 * ClassicLamps - 1 <= MaxPoints && 4 * MLamps <= MaxPoints,
                      "Shift lamp masks must fit one MOST polygon");
        for (int i = on; i < ClassicLamps; ++i) {
            double a = (i + .215) / ClassicLamps, b = (i + .785) / ClassicLamps;
            mask.push(lampPoint(a, 111));
            mask.push(lampPoint(a, 107.75));
            mask.push(lampPoint(b, 107.75));
            mask.push(lampPoint(b, 111));
        }
        for (int i = ClassicLamps - 1; i > on; --i) mask.push(lampPoint(double(i) / ClassicLamps, 111));
        mask.finish(pic, cover());
        Path rim = {};
        for (int i = 0; i <= 16; ++i) rim.push(lampPoint(i / 16., 112));
        for (int i = 16; i >= 0; --i) rim.push(lampPoint(i / 16., 110));
        rim.finish(pic, clear);
    }
    static Point lampPoint(double t, double radius) {
        return sectorPoint(t, radius, 114);
    }
    void classicLive() {
        lamps(false);
        double end = double(rpm < red - 500 ? rpm : red - 500) / maximum;
        if (end > 0) {
            Path p = {};
            p.push(polarPoint(0, 99));
            for (int i = 1; i <= 7; ++i) {
                double t = i / 8.;
                if (t - .011 >= end) break;
                p.push(polarPoint(t - .011, 99));
                if (t + .011 < end) {
                    p.push(polarPoint(t - .009, 96));
                    p.push(polarPoint(t + .009, 96));
                    p.push(polarPoint(t + .011, 99));
                }
            }
            p.push(polarPoint(end, 99));
            p.push(polarPoint(end, 95.7));
            for (int j = 8; j >= 0; --j)
                if (j / 9. < end) p.push(polarPoint(j / 9., 95.7));
            p.finish(pic, bright());
        }
        classicIndex(true);
        gear(false);
    }
    void gear(bool m) {
        char ch = mostGearLetter(f.gear);
        if (ch == '4') {
            static const Point wideFour[] = {{20, 54}, {33, 43}, {41, 43}, {41, 54}, {44, 54}, {44, 58},
                                             {41, 58}, {41, 62}, {35, 62}, {35, 58}, {20, 58}, {20, 54},
                                             {25, 54}, {35, 46}, {35, 54}, {25, 54}};
            static const Point four[] = {{60, 33}, {65, 33}, {65, 50}, {67, 50}, {67, 55}, {65, 55},
                                         {65, 61}, {61, 61}, {61, 55}, {51, 55}, {51, 50}, {60, 33},
                                         {61, 40}, {55, 50}, {61, 50}, {61, 40}};
            pic.add(accent, m ? wideFour : four, 16);
        } else if (m)
            figure(ch, 20, 43, 25, 20);
        else
            figure(ch, 51, 33, 17, 29);
    }
    void mLive() {
        lamps(true);
        const int s = mpos(rpm);
        static const int knots[] = {-10, 97, 111, 126, 140, 156, 510};
        int end = clamp(s - 9, 0, mpos(red - 500));
        if (end) {
            Path fill = {};
            fill.push(mpoint(0, 8));
            // Merge the bend samples and tick notches in along-track order.
            int j = 1;
            for (int n = 1000; n <= maximum; n += 1000) {
                int t = mpos(n);
                while (j < 6 && knots[j] < end && knots[j] < t - 7) fill.push(mpoint(knots[j++], 8));
                if (t - 7 >= end) break;
                while (j < 6 && knots[j] <= t + 7) ++j;
                fill.push(mpoint(t - 7, 8));
                if (t + 7 < end) {
                    fill.push(mpoint(t - 5, 15));
                    fill.push(mpoint(t + 5, 15));
                    fill.push(mpoint(t + 7, 8));
                }
            }
            fill.push(mpoint(end, 8));
            fill.push(mpoint(end, 15));
            for (int i = 5; i > 0; --i)
                if (knots[i] < end) fill.push(mpoint(knots[i], 15));
            fill.push(mpoint(0, 15));
            fill.finish(pic, bright());
        }
        // Keep the pointer legible against both the rail and the red band.
        const int m = clamp(s, 7, 493);
        quad(cover(), mpoint(m - 10, -3), mpoint(m + 10, -3), mpoint(m + 10, 25), mpoint(m - 10, 25));
        quad(bright(), mpoint(m - 5, -3), mpoint(m + 5, -3), mpoint(m + 5, 25), mpoint(m - 5, 25));
        gear(true);
    }

    void live() {
        pic.count = 0;
        pic.failed = false;
        if (!valid(f.settings)) {
            pic.failed = true;
            return;
        }
        // On the native fit, explicitly open a transparent window before
        // painting the opaque mask. The glass fit starts transparent.
        if (native) box(Ink(9), 0, 0, Width, Height);
        if (f.settings.layout == Classic) return classicLive();
        if (f.settings.layout == MView) return mLive();
        if (f.settings.layout == Shift) {
            const int lit = (14 * rpm + maximum) / (2 * maximum);
            if (lit < 7) {
                int x = 1 + 6 * lit, y = 18 - 3 * lit;
                Point mask[] = {at(x, 0),   at(118 - x, 0), at(118 - x, y + 19),
                                at(73, 16), at(45, 16),     at(x, y + 19)};
                pic.add(cover(), mask, 6);
            }
            figure(mostGearLetter(f.gear), 48, 3, 22, 39);
            rpmNumber(49, 45, 58, 18, 12);
            return;
        }
        const bool meter = f.settings.layout == GMeter;
        if (!meter && f.settings.layout != Output && f.settings.layout != Warmup) {
            pic.failed = true;
            return;
        }
        // The labels and G ring are always exposed. Crop only the
        // unfilled right end of the bar. Leave room for ±1 px of fit.
        if (rpm < maximum) {
            const int x = meter ? 62 + 55 * rpm / maximum : 1 + 116 * rpm / maximum;
            box(cover(), x, meter ? 26 : 34, 119 - x, meter ? 9 : 10);
        }
        if (meter) {
            int lat = f.lateral == Missing ? 0 : f.lateral;
            int lon = f.longitudinal == Missing ? 0 : f.longitudinal;
            bool absent = f.lateral == Missing && f.longitudinal == Missing;
            if (absent) box(cover(), 73, 18, 7, 7);
            figure(mostGearLetter(f.gear), 62, 36, 14, 27);
            int m = int(sqrt(double(lat) * lat + double(lon) * lon));
            if (absent) {
                value(Missing, 83, 3, 40, 20, 16);
            } else {
                int g = (m * 1000 + 4903) / 9807;
                value(g / 100, 68, 3, 12, 20, 11);
                figure('0' + g / 10 % 10, 80, 3, 11, 20);
                figure('0' + g % 10, 93, 3, 11, 20);
            }
            rpmNumber(97, 36, 38, 16, 8);
            if (!absent)
                dot(30 + meterOffset(lat, m) * 21 / 108, 33 + meterOffset(lon, m) * 21 / 108, 5, Ink(11));
        } else {
            const bool oil = f.settings.layout == Warmup;
            const int power = f.rpm == Missing || f.torque == Missing
                                  ? Missing
                                  : (f.rpm * f.torque + (f.torque < 0 ? -4775 : 4775)) / 9550;
            value(oil ? f.oil : f.torque, 28, 14, 49, 18, 13);
            value(oil ? f.engine : power, 89, 14, 49, 18, 13);
            // Give the gear its own solid glyph rather than cutting a
            // moving hole out of a coloured rectangle.
            figure(mostGearLetter(f.gear), 3, 45, 14, 18);
            rpmNumber(56, 45, 54, 18, 11);
        }
    }

    // Fixed artwork. Sample the outline at four positions per pixel before
    // converting to the terminal's 1:5:5:5 colour format.
    enum { Snow = 0xf6fafb, Ice = 0x7bdaff, Gold = 0xffd726, Red = 0xf8303e, Grey = 0x5c646b };
    void rpmNumber(int center, int top, int span, int height, int w) {
        const Ink saved = accent;
        accent = rpm >= red ? Ink(5) : rpm >= red - 500 ? Ink(11) : bright();
        value(f.rpm, center, top, span, height, w);
        accent = saved;
    }
    unsigned tint(int v) const { return v >= red ? Red : v >= red - 500 ? Gold : Snow; }
    unsigned base(double x, double y) const {
        if (f.settings.layout == Classic) {
            double t = .5 + atan2(x - 59, 114 - y) / 1.092576;
            if (t < 0 || t >= 1) return 0;
            double r = hypot(x - 59, 114 - y);
            int i = int(t * 8);
            double u = t * 8 - i;
            if (r > 105.75 && r <= 111 && u > .105 && u < .895) return i < WarningLamps ? Gold : Red;
            if (r > 102 && r <= 103.5) return Snow;
            if (r < 95 || r > 101) return 0;
            if ((u < .035 || u > .965) && r > 96.5) return Snow;
            return t * maximum >= red ? Red : t * maximum >= red - 500 ? Gold : 0x3f5866;
        }
        if (f.settings.layout == MView) {
            if (y >= 2 && y < 8) {
                double u = x + y - 42;
                if (u >= 0 && u < 76 && (u >= 64 || fmod(u, 8) < 6)) return u < 48 ? Gold : Red;
            }
            double a = 33 - x, b = 32.16 - y;
            double theta = atan2(a, b);
            double s = 156 + (x - 33) / .24, d = (y - 12) / .24;
            if (a > 0) {
                if (theta > .6981317008) {
                    s = 156 - 84 * .6981317008 + (-a * .76604444 + b * .64278761) / .24;
                    d = 84 - (a * .64278761 + b * .76604444) / .24;
                } else {
                    s = 156 - theta * 84;
                    d = 84 - hypot(a, b) / .24;
                }
            }
            if (s < 0 || s > 500 || d < 0) return 0;

            if (d > 19) return 0;
            double tick = fabs(s - round(s * maximum / 500000.) * 500000. / maximum);
            if (d < 5 || (tick < 2 && d < 13)) return Snow;
            if (tick < 6 && d < 16) return 0x16191c;
            return d >= 7 && s >= mpos(red - 500) ? (s >= mpos(red) ? Red : Gold) : Grey;
        }
        if (f.settings.layout == GMeter) {
            double a = x - 30, b = y - 33, r = hypot(a, b);
            if (x >= 75 && x < 78 && y >= 20 && y < 23) return Snow;
            if (r >= 26 && r < 28) return Ice;
            if (r > 21 && r < 28 && (fabs(a) < 1 || fabs(b) < 1 || fabs(fabs(a) - fabs(b)) < 1))
                return Snow;
            if (r <= 28 && (fabs(a) < 1 || fabs(b) < 1)) return Grey;
            if (r > 14.5 && r < 15.5) return 0x354e63;
            if (x >= 63 && x < 116 && y >= 28 && y < 33 && fmod(x - 63, 4.4) < 3.8)
                return tint(int((x - 63) * maximum / 53));
        } else if (f.settings.layout == Shift) {
            double a = 57 - fabs(x - 59), b = y + a * .5;
            if (a >= 0 && a < 42 && fmod(a, 6) < 4 && b >= 22 && b < 35)
                return tint(int((floor(a / 6) + .5) * maximum / 7));
            for (int i = 0; i < 2; ++i) {
                double v = fabs(x - 59) + 7 - fabs(y - 36) * .875;
                if (fabs(y - 36) <= 8 && v >= 34 - i * 9 && v < 40 - i * 9) return i ? Gold : Grey;
            }
        } else {
            if ((x >= 58 && x < 60 && y >= 3 && y < 32) || (x >= 22 && x < 23.5 && y >= 46 && y < 62))
                return Grey;
            double a = x - 3 - (42 - y) * 3 / 6;
            if (a >= 0 && a < 113 && y >= 36 && y < 42 && fmod(a, 9.5) < 7.5)
                return tint(int((floor(a / 9.5) + .5) * maximum / 12));
        }
        return 0;
    }
    // Rasterise the existing vector font only when the background changes.
    void labels() {
        pic.count = 0;
        pic.failed = false;
        switch (f.settings.layout) {
        case MView:
            break; // Pixel-fitted scale, drawn below.
        case Output:
            label("Nm", 28, 2);
            label("kW", 89, 2);
            label("RPM", 99, 49);
            break;
        case Warmup:
            label("OIL oC", 28, 2);
            label("ENG oC", 89, 2);
            label("RPM", 99, 49);
            break;
        case GMeter:
            label("G", 112, 12);
            label("RPM", 97, 54);
            break;
        case Shift:
            label("RPM", 99, 49);
            break;
        }
    }
    static bool inside(const Polygon& p, double x, double y) {
        bool in = false;
        for (unsigned i = 0, j = p.count - 1; i < p.count; j = i++) {
            Point a = p.points[i], b = p.points[j];
            if ((a.y > y) != (b.y > y) && x < a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)) in = !in;
        }
        return in;
    }
    uint16_t pixel(unsigned rgb) const {
        int q = f.settings.brightness;
        unsigned r = (rgb >> 16) * q / 800, g = ((rgb >> 8) & 255) * q / 800, b = (rgb & 255) * q / 800;
        return (r | g | b) > 1 ? uint16_t(0x8000 | (r << 10) | (g << 5) | b) : 0;
    }
    // Tiny vector outlines lose their counters when sampled at this size.
    // These 9 x 12 masks have two-pixel stems and open counters. Only even
    // thousands are labelled on the available 5500 through 8000 RPM scales.
    void scaleLabels(uint16_t* pixels) const {
        static const uint16_t masks[][12] = {
            {0x07c, 0x0fe, 0x1c7, 0x183, 0x183, 0x183, 0x183, 0x183, 0x183, 0x1c7, 0x0fe, 0x07c},
            {0x0fe, 0x1ff, 0x183, 0x003, 0x007, 0x00e, 0x01c, 0x038, 0x070, 0x0e0, 0x1ff, 0x1ff},
            {0x00e, 0x01e, 0x03e, 0x076, 0x0e6, 0x1c6, 0x186, 0x1ff, 0x1ff, 0x006, 0x006, 0x006},
            {0x07e, 0x0fe, 0x1c0, 0x180, 0x1fc, 0x1fe, 0x187, 0x183, 0x183, 0x1c7, 0x0fe, 0x07c},
            {0x0fe, 0x1ff, 0x183, 0x183, 0x0ee, 0x07c, 0x0fe, 0x183, 0x183, 0x183, 0x1ff, 0x0fe}};
        for (int n = 0; n <= maximum && n <= 8000; n += 2000) {
            Point center = mpoint(mpos(n), 65);
            int x0 = clamp(center.x, 7, Right - 4) - 4, y0 = center.y - 6;
            for (int y = 0; y < 12; ++y)
                for (int x = 0; x < 9; ++x)
                    if (masks[n / 2000][y] & (0x100u >> x))
                        pixels[((y0 + y) * Stride + x0 + x) ^ 1] = pixel(Snow);
        }
    }
    bool encode(mosthud::Picture& out) {
        labels();
        if (pic.failed) return false;
        static uint16_t pixels[Pixels];
        for (int y = 0; y < Height; ++y)
            for (int x = 0; x < Stride; ++x) {
                unsigned r = 0, g = 0, b = 0;
                if (x >= 3 && x < Right && y >= 2 && y <= 62) {
                    for (int j = 0; j < 4; ++j) {
                        unsigned c = base(x + .25 + (j % 2) * .5, y + .25 + (j / 2) * .5);
                        r += c >> 16;
                        g += (c >> 8) & 255;
                        b += c & 255;
                    }
                }
                pixels[(y * Stride + x) ^ 1] = pixel(((r / 4) << 16) | ((g / 4) << 8) | (b / 4));
            }
        if (f.settings.layout == MView) scaleLabels(pixels);
        for (unsigned i = 0; i < pic.count; ++i) {
            const Polygon& p = pic.shapes[i];
            int x0 = Right, x1 = Left, y0 = Bottom, y1 = Top;
            for (int j = 0; j < p.count; ++j) {
                Point a = p.points[j];
                if (a.x < x0) x0 = a.x;
                if (a.x > x1) x1 = a.x;
                if (a.y < y0) y0 = a.y;
                if (a.y > y1) y1 = a.y;
            }
            if (x1 >= Width || y1 >= Height) return false;
            uint16_t ink = pixel(f.settings.color == 0 ? Ice : Snow);
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                    if (inside(p, x + .5, y + .5)) {
                        pixels[(y * Stride + x) ^ 1] = ink;
                        if (x + 1 < Right) pixels[(y * Stride + x + 1) ^ 1] = ink;
                    }
        }
        // Swap adjacent pixels before RLE. The terminal consumes packed
        // four-byte words in reverse order after the big-endian size header.
        unsigned at = 4;
        uint8_t* buf = out.bytes;
        buf[0] = buf[2] = 0;
        buf[1] = Width;
        buf[3] = Height;
        for (int i = 0; i < Pixels;) {
            bool run = i + 1 < Pixels && pixels[i] == pixels[i + 1];
            int j = i + 1;
            while (j < Pixels && j - i < 128) {
                if (run ? pixels[j] != pixels[i] : j + 1 < Pixels && pixels[j] == pixels[j + 1]) break;
                ++j;
            }
            int words = run ? 1 : j - i;
            if (at + 1 + 2 * words + 3 > mosthud::Picture::Limit) return false;
            buf[at++] = uint8_t((run ? 128 : 0) + j - i - 1);
            for (int k = 0; k < words; ++k) {
                uint16_t v = pixels[i + k];
                buf[at++] = uint8_t(v >> 8);
                buf[at++] = uint8_t(v);
            }
            i = j;
        }
        while (at % 4) buf[at++] = 0;
        for (unsigned i = 4; i < at; i += 4) {
            uint8_t a = buf[i], b = buf[i + 1];
            buf[i] = buf[i + 3];
            buf[i + 1] = buf[i + 2];
            buf[i + 2] = b;
            buf[i + 3] = a;
        }
        out.size = at;
        return true;
    }
};
} // namespace wa
} // namespace sport
