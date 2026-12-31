// F30 6WA colour mode. One 0x83 picture at the origin of the 126 x 77
// guidance pair. Only the foreground is sent on a change of readings.
#pragma once
#include "wa_126.hpp"
#include "rle32.hpp"

namespace sport {
namespace wa {
struct ColourDial : Dial126 {
    enum { Stride = 128, Pixels = Stride * Height };
    static Ink reveal() { return Ink(9); }
    static Ink bright() { return Ink(6); }
    ColourDial(Picture& p, const Frame& data) : Dial126(p, data) {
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
    int classicThreshold(int i) const { return (((2 * i + 1) * 255 + 8) / 16 * maximum + 127) / 255; }
    int mpos(int v) const { return (v * 500 + maximum / 2) / maximum; }
    // Approach each unlit cell from the top. Diagonal return edges through
    // other cells leave bright pixels on the terminal's inclusive raster.
    void lamps(bool m) {
        int count = m ? 9 : 8;
        int on = 0;
        while (on < count && rpm >= (m ? (on >= 6 ? red : red - 500 + on * 500 / 6) : classicThreshold(on)))
            ++on;
        bool split = count - on > (m ? 5 : 4);
        for (int bank = 0; bank <= (split ? 1 : 0); ++bank) {
            int a = bank ? (m ? 73 : 59) : 0, b = (!split || bank) ? 125 : (m ? 73 : 59);
            Path p = {};
            p.push(at(a, 0));
            for (int i = bank ? 4 : on; i < (split && !bank ? 4 : count); ++i) {
                Point edge;
                if (m) {
                    int x = 34 + i * 8, w = i == 8 ? 12 : 6;
                    edge = at(x + 6, 3);
                    p.push(at(edge.x, 0));
                    p.push(edge);
                    p.push(at(x + w + 4, 3));
                    p.push(at(x + w, 7));
                    p.push(at(x + 2, 7));
                } else {
                    Point cell[6];
                    for (int j = 0; j < 3; ++j) {
                        double t = (i + .115 + .385 * j) / 8;
                        cell[j] = polarPoint(t, 110);
                        cell[5 - j] = polarPoint(t, 107);
                    }
                    int start = i < 4 ? 2 : 0;
                    edge = cell[start];
                    p.push(at(edge.x, 0));
                    for (int j = 0; j < 6; ++j) p.push(cell[(start + j) % 6]);
                }
                p.push(edge);
                p.push(at(edge.x, 0));
            }
            p.push(at(b, 0));
            p.push(at(b == 73 ? 63 : b, m ? 10 : 76));
            p.push(at(a == 73 ? 63 : a, m ? 10 : 76));
            p.finish(pic, reveal());
        }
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
        const int s = mpos(rpm), l = clamp(s - 5, 0, 490), r = l + 10;
        static const int knots[] = {-10, 97, 111, 126, 140, 156, 510};
        Path p = {};
        p.push(at(0, 10));
        p.push(at(125, 10));
        p.push(at(125, 76));
        p.push(at(0, 76));
        p.push(at(0, 10));
        for (int j = 0; j < 7; ++j) {
            int v = knots[j];
            if (v < l - 3) p.push(mpoint(v, v <= 97 ? 12 : 14));
        }
        p.push(mpoint(l - 3, l <= 100 ? 12 : 14));
        p.push(mpoint(l - 3, 5));
        p.push(mpoint(r + 3, 5));
        p.push(mpoint(r + 3, r <= 94 ? 12 : 14));
        for (int j = 0; j < 7; ++j) {
            int v = knots[j];
            if (v > r + 3) p.push(mpoint(v, v <= 97 ? 12 : 14));
        }
        for (int j = 6; j >= 0; --j) p.push(mpoint(knots[j], 39));
        p.push(mpoint(-10, 12));
        p.finish(pic, reveal());
        // Open a narrow window onto the red strip just below the rail.
        quad(reveal(), mpoint(l, 19), mpoint(r, 19), mpoint(r, 35), mpoint(l, 35));
        int end = clamp(s - 7, 0, mpos(red - 500));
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
        gear(true);
    }
    // The part outside the transparent polygon hides the unused tachometer.
    void live() {
        pic.count = 0;
        pic.failed = false;
        if (f.settings.layout == Classic) return classicLive();
        if (f.settings.layout == MView) return mLive();
        const double q = double(rpm) / maximum;
        if (f.settings.layout == Shift) {
            int x = 2 + int(41 * q + .5), y = clamp(19 - (x - 2) / 2, 0, 19);
            Point mask[] = {at(0, 0),       at(44, 0),  at(x, y),
                            at(x, y + 19),  at(44, 17), at(44, 0),
                            at(74, 0),      at(74, 17), at(118 - x, y + 19),
                            at(118 - x, y), at(74, 0),  at(125, 0),
                            at(125, 76),    at(0, 76)};
            pic.add(reveal(), mask, 14);
            figure(mostGearLetter(f.gear), 48, 4, 22, 40);
            rpmNumber(49, 48, 58, 18, 12);
            return;
        }
        bool meter = f.settings.layout == GMeter;
        int x = meter ? 63 + int(53 * q + .5) : 2 + int(114 * q + .5);
        int a = meter ? 27 : 35, b = meter ? 34 : 44;
        // The extra notch on Output and Warm-up hides the coloured patch.
        // Only the gear glyph below opens it up to the windshield.
        Point mask[] = {at(0, 0),  at(125, 0), at(125, a),  at(x, a),
                        at(x, b),  at(125, b), at(125, 76), at(0, 76),
                        at(0, 67), at(18, 67), at(18, 45),  at(0, 45)};
        pic.add(reveal(), mask, meter ? 8 : 12);
        if (meter) {
            figure(mostGearLetter(f.gear), 62, 37, 14, 29);
            rpmNumber(97, 37, 38, 16, 8);
            int lat = f.lateral == Missing ? 0 : f.lateral,
                lon = f.longitudinal == Missing ? 0 : f.longitudinal;
            if (f.lateral == Missing && f.longitudinal == Missing) {
                value(Missing, 83, 3, 40, 20, 16);
                return;
            }
            int m = int(sqrt(double(lat) * lat + double(lon) * lon)), g = (m * 1000 + 4903) / 9807;
            value(g / 100, 68, 3, 12, 20, 11);
            box(accent, 75, 20, 3, 3);
            figure('0' + g / 10 % 10, 79, 3, 11, 20);
            figure('0' + g % 10, 92, 3, 11, 20);
            int dx = meterOffset(lat, m) * 21 / 108, dy = meterOffset(lon, m) * 21 / 108;
            if (dx || dy) {
                int i = dx * dx < dy * dy, j = 1 - i;
                quad(Ink(11), at(30 - i, 33 - j), at(30 + i, 33 + j), at(30 + dx + i, 33 + dy + j),
                     at(30 + dx - i, 33 + dy - j));
            }
            dot(30 + dx, 33 + dy, 5, Ink(11));
        } else {
            int power =
                f.torque == Missing ? Missing : (f.rpm * f.torque + (f.torque < 0 ? -4775 : 4775)) / 9550;
            bool oil = f.settings.layout == Warmup;
            value(oil ? f.oil : f.torque, 28, 14, 49, 19, 13);
            value(oil ? f.engine : power, 89, 14, 49, 19, 13);
            const Ink saved = accent;
            accent = reveal();
            figure(mostGearLetter(f.gear), 3, 47, 14, 19);
            accent = saved;
            rpmNumber(55, 48, 53, 18, 11);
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
            if (r > 106 && r <= 111 && u > .04 && u < .96) return tint(classicThreshold(i));
            if (r > 102.5 && r <= 104) return Snow;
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
            if (d >= 20 && d < 33) return Red;
            if (d > 19) return 0;
            double tick = fabs(s - round(s * maximum / 500000.) * 500000. / maximum);
            if (d < 5 || (tick < 2 && d < 13)) return Snow;
            if (tick < 6 && d < 16) return 0x16191c;
            return d >= 7 && s >= mpos(red - 500) ? (s >= mpos(red) ? Red : Gold) : Grey;
        }
        if (f.settings.layout == GMeter) {
            double a = x - 30, b = y - 33, r = hypot(a, b);
            if (r >= 26 && r < 28) return Ice;
            if (r > 21 && r < 28 && (fabs(a) < 1 || fabs(b) < 1 || fabs(fabs(a) - fabs(b)) < 1))
                return Snow;
            if (r <= 28 && (fabs(a) < 1 || fabs(b) < 1)) return Grey;
            if (r > 14.5 && r < 15.5) return 0x354e63;
            if (x >= 63 && x < 116 && y >= 28 && y < 33 && fmod(x - 63, 4.4) < 3.8)
                return tint(int((x - 63) * maximum / 53));
        } else if (f.settings.layout == Shift) {
            double a = 57 - fabs(x - 59), b = y + a * .5;
            if (a >= 0 && a < 42 && fmod(a, 6) < 4.4 && b >= 22 && b < 35)
                return tint(int((floor(a / 6) + .5) * maximum / 7));
            for (int i = 0; i < 2; ++i) {
                double v = fabs(x - 59) + 7 - fabs(y - 36) * .875;
                if (fabs(y - 36) <= 8 && v >= 34 - i * 9 && v < 40 - i * 9) return i ? Gold : Grey;
            }
        } else {
            if (x >= 3 && x < 17 && y >= 47 && y < 66) return f.settings.color == 0 ? Ice : Snow;
            if ((x >= 58 && x < 60 && y >= 3 && y < 33) || (x >= 22 && x < 23.5 && y >= 48 && y < 65))
                return Grey;
            double a = x - 2 - (43 - y) * 3 / 7;
            if (a >= 0 && a < 114 && y >= 36 && y < 43 && fmod(a, 9.5) < 7.5)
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
            label("Nm", 28, 1);
            label("kW", 89, 1);
            label("RPM", 99, 53);
            break;
        case Warmup:
            label("OIL oC", 28, 1);
            label("ENG oC", 89, 1);
            label("RPM", 99, 53);
            break;
        case GMeter:
            label("G", 111, 12);
            label("RPM", 97, 56);
            break;
        case Shift:
            label("RPM", 99, 53);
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
                if (x >= 2 && x <= Right && y >= Top && y <= Bottom) {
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
                        if (x + 1 <= Right) pixels[(y * Stride + x + 1) ^ 1] = ink;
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
