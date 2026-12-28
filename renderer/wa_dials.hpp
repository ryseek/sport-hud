// Compact F3x 6WA guidance picture. Coordinates are inclusive and local
// to the smaller of the two known windshield layouts (120 by 72).
#pragma once
#include "layouts.hpp"
#include <math.h>

namespace sport {
namespace wa {
enum { W = 120, H = 72, MaxPoints = 40, MaxShapes = 160 };
enum Ink : uint8_t { Amber = 2, Dim = 3, White = 4 };

inline int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

struct Point {
    uint8_t x, y;
};
struct Polygon {
    uint8_t ink, count;
    Point points[MaxPoints];

    // MOST ImageAddPolygon. Each buffer gets its own sequence of item IDs.
    unsigned packet(uint8_t* dst, uint8_t slot, uint8_t item, int dx = 0, int dy = 0, int width = W) const {
        dst[0] = dst[2] = 0;
        dst[1] = slot;
        dst[3] = item;
        dst[4] = 3;
        dst[5] = count;
        for (unsigned j = 0; j < count; ++j) {
            dst[6 + 4 * j] = dst[8 + 4 * j] = 0;
            // The centred F10 Classic icon clips two columns on each side.
            dst[7 + 4 * j] = uint8_t(clamp(points[j].x + dx, 0, width - 1));
            dst[9 + 4 * j] = uint8_t(points[j].y + dy);
        }
        return 6 + 4 * count;
    }
};

struct Picture {
    Polygon shapes[MaxShapes];
    unsigned count;
    bool failed;
    bool sameAs(const Picture& other) const {
        if (count != other.count) return false;
        for (unsigned i = 0; i < count; ++i) {
            const Polygon& a = shapes[i];
            const Polygon& b = other.shapes[i];
            if (a.ink != b.ink || a.count != b.count || memcmp(a.points, b.points, a.count * sizeof(Point)))
                return false;
        }
        return true;
    }
    void add(Ink ink, const Point* pts, int n) {
        if (n < 3 || n > MaxPoints || count >= MaxShapes) {
            failed = true;
            return;
        }
        Polygon& poly = shapes[count++];
        poly.ink = ink;
        poly.count = uint8_t(n);
        memcpy(poly.points, pts, n * sizeof(Point));
    }
};

inline Point xy(int x, int y) {
    Point p = {uint8_t(clamp(x, 0, W - 1)), uint8_t(clamp(y, 0, H - 1))};
    return p;
}
inline Point rounded(double x, double y) {
    return xy(int(x + .5), int(y + .5));
}

// Thin strokes retrace their path so the terminal fills no interior.
// This also lets a label use just one command per letter.
struct Dial {
    Picture& pic;
    const Frame& f;
    const int rpm, maximum, red;
    Ink accent, lit;
    Dial(Picture& p, const Frame& data)
        : pic(p), f(data), rpm(clamp(data.rpm, 0, data.settings.scale.maximum)),
          maximum(data.settings.scale.maximum), red(data.settings.scale.red),
          accent(data.settings.color == 2 ? Amber : White), lit(data.settings.color == 1 ? White : Amber) {}
    void quad(Ink c, Point a, Point b, Point d, Point e) {
        Point v[] = {a, b, d, e};
        pic.add(c, v, 4);
    }
    void rect(Ink c, int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) return;
        quad(c, xy(x, y), xy(x + w - 1, y), xy(x + w - 1, y + h - 1), xy(x, y + h - 1));
    }
    void hairline(Ink c, Point* pts, int n) {
        for (int i = 0; i < n; ++i) pts[n * 2 - 1 - i] = pts[i];
        pic.add(c, pts, n * 2);
    }
    void stroke(Ink c, const Point* v, int n) {
        // The firmware draws at double resolution then samples alternate
        // pixels. Snap each diagonal step to keep fine lettering continuous.
        Point pts[MaxPoints];
        int used = 1;
        pts[0] = v[0];
        for (int i = 1; i < n; ++i) {
            int dx = v[i].x - v[i - 1].x, dy = v[i].y - v[i - 1].y;
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            int steps = !ax || !ay ? 1 : (ax > ay ? ax : ay);
            for (int j = 1; j <= steps; ++j) {
                if (used == MaxPoints / 2) {
                    hairline(c, pts, used);
                    pts[0] = pts[used - 1];
                    used = 1;
                }
                pts[used++] = xy(v[i - 1].x + (dx * j + (dx < 0 ? -1 : 1) * steps / 2) / steps,
                                 v[i - 1].y + (dy * j + (dy < 0 ? -1 : 1) * steps / 2) / steps);
            }
        }
        if (used >= 2) hairline(c, pts, used);
    }
    void line(Ink c, Point a, Point b) {
        const Point seg[] = {a, b};
        stroke(c, seg, 2);
    }
    Ink lamp(int pos) const {
        if (pos >= red) return rpm >= pos ? White : Dim;
        if (rpm > 0 && rpm >= pos) return lit;
        return Dim;
    }
    Ink band(int pos) const { return pos >= red - 500 ? Amber : accent; }
    // Stroke paths on a 4 by 6 grid. Branches return to their junction.
    static const char* small(char ch) {
        switch (ch) {
        case '0':
            return "102031342515040110";
        case '1':
            return "0110150525";
        case '2':
            return "011020313213040535";
        case '3':
            return "00203122122332342505";
        case '4':
            return "000333232025";
        case 'S':
        case '5':
            return "3000022233342505";
        case '6':
            return "30100104152534332202";
        case '7':
            return "00303115";
        case '8':
            return "0222312010010204152535343222";
        case '9':
            return "053431201001021232";
        case 'A':
            return "0501102031353303";
        case 'C':
            return "301001041535";
        case 'E':
            return "30000222020535";
        case 'G':
            return "3010010415353313";
        case 'I':
            return "002010150525";
        case 'K':
            return "000502300235";
        case 'L':
            return "000535";
        case 'M':
            return "0500224045";
        case 'N':
            return "05003530";
        case 'O':
            return "102031342515040110";
        case 'P':
            return "05002031322202";
        case 'Q':
            return "2435150401102031342514";
        case 'R':
            return "050020313222021235";
        case 'T':
            return "00301015";
        case 'U':
            return "000415253430";
        case 'W':
            return "00051523354540";
        case 'k':
            return "000503310335";
        case 'm':
            return "05022225224245";
        case '-':
            return "0232";
        default:
            return 0;
        }
    }
    void text(const char* label, int center, int top, Ink c) {
        int left = center - (int(strlen(label)) * 5 - 1) / 2;
        for (const char* s = label; *s; ++s, left += 5) {
            if (*s == ' ') continue;
            const char* path = small(*s);
            if (!path) {
                pic.failed = true;
                return;
            }
            Point v[MaxPoints];
            int n = 0;
            for (; *path && n < MaxPoints / 2; path += 2)
                v[n++] = xy(left + path[0] - '0', top + path[1] - '0');
            if (*path) pic.failed = true;
            stroke(c, v, n);
        }
    }
    // Condensed instrument numerals. Each path is one filled polygon.
    // The top edge connects the inner and outer contours of a closed glyph.
    void digit(char key, int x, int y, int w, int h, Ink c) {
        const Point* path = 0;
        unsigned n = 0;
        switch (key) {
        case '0': {
            static const Point pts[] = {{3, 0},  {6, 0},  {8, 2},  {9, 5},  {9, 11}, {8, 14},
                                        {6, 16}, {3, 16}, {1, 14}, {0, 11}, {0, 5},  {1, 2},
                                        {3, 0},  {3, 3},  {2, 5},  {2, 11}, {3, 13}, {6, 13},
                                        {7, 11}, {7, 5},  {6, 3},  {3, 3}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '1': {
            static const Point pts[] = {{1, 3}, {5, 0}, {6, 0}, {6, 16}, {4, 16}, {4, 4}, {1, 6}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '2': {
            static const Point pts[] = {{0, 1},  {3, 0},  {6, 0},  {9, 3}, {9, 6}, {3, 14}, {9, 14},
                                        {9, 16}, {0, 16}, {0, 14}, {6, 6}, {6, 3}, {3, 3},  {0, 4}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '3': {
            static const Point pts[] = {{0, 1},  {3, 0},  {6, 0},  {9, 3},  {9, 6},  {7, 8},
                                        {9, 10}, {9, 13}, {6, 16}, {1, 16}, {0, 13}, {5, 13},
                                        {6, 12}, {6, 10}, {5, 9},  {2, 9},  {2, 7},  {5, 7},
                                        {6, 6},  {6, 4},  {5, 3},  {0, 4}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '4': {
            static const Point pts[] = {{6, 0},  {8, 0},  {8, 10}, {9, 10}, {9, 12}, {8, 12},
                                        {8, 16}, {6, 16}, {6, 12}, {0, 12}, {0, 10}, {6, 0},
                                        {6, 4},  {2, 10}, {6, 10}, {6, 4}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '5': {
            static const Point pts[] = {{1, 0},  {9, 0},  {9, 2},  {3, 2},  {3, 6},  {6, 6},
                                        {9, 9},  {9, 13}, {6, 16}, {1, 16}, {0, 13}, {6, 13},
                                        {7, 12}, {7, 10}, {5, 8},  {0, 8}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '6': {
            static const Point pts[] = {{3, 6},  {6, 6},  {9, 9},  {9, 13}, {6, 16}, {3, 16},
                                        {0, 13}, {0, 7},  {1, 3},  {4, 0},  {8, 0},  {8, 2},
                                        {5, 2},  {3, 4},  {3, 6},  {3, 8},  {2, 10}, {2, 12},
                                        {4, 14}, {6, 14}, {7, 12}, {7, 10}, {5, 8},  {3, 8}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '7': {
            static const Point pts[] = {{0, 0}, {9, 0}, {9, 3}, {4, 16}, {1, 16}, {6, 3}, {0, 3}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '8': {
            static const Point pts[] = {{3, 0},  {6, 0},  {9, 3},  {9, 6},  {7, 8},  {9, 10}, {9, 13},
                                        {6, 16}, {3, 16}, {0, 13}, {0, 10}, {2, 8},  {0, 6},  {0, 3},
                                        {3, 0},  {3, 2},  {2, 4},  {2, 6},  {3, 7},  {3, 9},  {2, 10},
                                        {2, 12}, {3, 14}, {6, 14}, {7, 12}, {7, 10}, {6, 9},  {3, 9},
                                        {3, 7},  {6, 7},  {7, 6},  {7, 4},  {6, 2},  {3, 2}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '9': {
            static const Point pts[] = {{6, 10}, {3, 10}, {0, 7},  {0, 3},  {3, 0},  {6, 0},
                                        {9, 3},  {9, 9},  {8, 13}, {5, 16}, {1, 16}, {1, 14},
                                        {4, 14}, {6, 12}, {6, 10}, {6, 8},  {7, 6},  {7, 4},
                                        {5, 2},  {3, 2},  {2, 4},  {2, 6},  {4, 8},  {6, 8}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case 'D': {
            static const Point pts[] = {{0, 0}, {6, 0},  {9, 3},  {9, 13}, {6, 16}, {0, 16}, {0, 0},
                                        {2, 3}, {2, 13}, {5, 13}, {7, 11}, {7, 5},  {5, 3},  {2, 3}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case 'P': {
            static const Point pts[] = {{0, 0}, {6, 0}, {9, 3}, {9, 7}, {6, 10}, {2, 10}, {2, 16}, {0, 16},
                                        {0, 0}, {2, 3}, {2, 7}, {5, 7}, {6, 6},  {6, 4},  {5, 3},  {2, 3}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case 'R': {
            static const Point pts[] = {{0, 0},  {6, 0},  {9, 3},  {9, 7},  {6, 10}, {9, 16}, {6, 16},
                                        {3, 10}, {2, 10}, {2, 16}, {0, 16}, {0, 0},  {2, 3},  {2, 7},
                                        {5, 7},  {6, 6},  {6, 4},  {5, 3},  {2, 3}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case 'N': {
            static const Point pts[] = {{0, 0},  {2, 0},  {7, 11}, {7, 0},  {9, 0},
                                        {9, 16}, {7, 16}, {2, 5},  {2, 16}, {0, 16}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        case '-': {
            static const Point pts[] = {{0, 7}, {9, 7}, {9, 9}, {0, 9}};
            path = pts;
            n = sizeof(pts) / sizeof(*pts);
            break;
        }
        default:
            pic.failed = true;
            return;
        }
        Point v[MaxPoints];
        for (unsigned i = 0; i < n; ++i) {
            v[i] = xy(x + (path[i].x * (w - 1) + 4) / 9, y + (path[i].y * (h - 1) + 8) / 16);
        }
        pic.add(c, v, n);
    }
    void gear(int center, int top) {
        char ch = mostGearLetter(f.gear);
        digit(ch, center - 6, top, 13, 22, White);
    }
    void numeric(int val, int center, int top, int width = 7) {
        char buf[16];
        if (val == Missing)
            strcpy(buf, "-");
        else
            snprintf(buf, sizeof(buf), "%d", val);
        int n = int(strlen(buf));
        if (n >= 4) width = 6;
        if (n == 5) width = 5;
        int x = center - ((width + 1) * n - 1) / 2;
        for (int i = 0; i < n; ++i, x += width + 1) digit(buf[i], x, top, width, 12, White);
    }
    void rpmText(int cx, int y, bool split = false) {
        char buf[16];
        if (f.rpm == Missing)
            strcpy(buf, "-");
        else
            snprintf(buf, sizeof(buf), "%d", f.rpm);
        if (split) {
            text(buf, cx, y, band(rpm));
            text("RPM", cx, y + 8, White);
        } else {
            const int start = cx - (int(strlen(buf)) * 5 + 16) / 2;
            text(buf, start + (int(strlen(buf)) * 5 - 1) / 2, y, band(rpm));
            text("RPM", start + int(strlen(buf)) * 5 + 9, y, White);
        }
    }
    // Same 62.6 degree circular sector and eight outer cells as Classic.
    static Point arcPoint(double t, double r) {
        double a = (t - .5) * 1.092576;
        return rounded(59.5 + sin(a) * r, 113 - cos(a) * r);
    }
    void arc(double a, double b, int low, int high, Ink ink, int sections) {
        if (b <= a) return;
        Point v[MaxPoints];
        for (int i = 0; i <= sections; ++i) {
            double at = a + (b - a) * i / sections;
            v[i] = arcPoint(at, low);
            v[2 * sections + 1 - i] = arcPoint(at, high);
        }
        pic.add(ink, v, 2 * sections + 2);
    }
    void classic() {
        arc(0, 1, 95, 99, Dim, 16);
        arc(0, double(rpm) / maximum, 95, 99, accent, 16);
        arc(double(red - 500) / maximum, 1, 95, 99, Amber, 6);
        for (int i = 0; i < 8; ++i) {
            double a = (i + .08) / 8, b = (i + .92) / 8;
            int pos = (2 * i + 1) * maximum / 16;
            if (rpm >= pos)
                arc(a, b, 104, 107, pos >= red ? White : lit, 2);
            else {
                Ink c = pos >= red ? Amber : Dim;
                Point v[MaxPoints] = {arcPoint(a, 104), arcPoint((a + b) / 2, 104), arcPoint(b, 104),
                                      arcPoint(b, 107), arcPoint((a + b) / 2, 107), arcPoint(a, 107),
                                      arcPoint(a, 104)};
                stroke(c, v, 7);
            }
            double tick = double(i) / 8;
            line(rpm && i * maximum / 8 <= rpm && i * maximum / 8 < red - 500 ? Dim : White,
                 arcPoint(tick, 96), arcPoint(tick, 99));
        }
        Point edge[17];
        for (int i = 0; i <= 16; ++i) edge[i] = arcPoint(i / 16., 101);
        stroke(White, edge, 17);
        gear(60, 36);
    }
    void ribbon() {
        for (int i = 0; i < 36; ++i) {
            const int h = i % 6 == 0 ? 5 : 3;
            rect(lamp((2 * i + 1) * maximum / 72), 6 + i * 3, 15 - h, 2, h);
        }
        rect(Dim, 6, 16, 107, 1);
        rect(band(rpm), 6, 16, 107 * rpm / maximum, 1);
    }
    void output() {
        ribbon();
        int kw = Missing;
        if (f.torque != Missing && f.rpm != Missing) {
            int product = f.torque * f.rpm;
            kw = (product + (product < 0 ? -4775 : 4775)) / 9550;
        }
        text("TORQUE", 23, 23, accent);
        text("POWER", 96, 23, accent);
        numeric(f.torque, 23, 33);
        numeric(kw, 96, 33);
        text("Nm", 23, 49, White);
        text("EST kW", 96, 49, White);
        line(Dim, xy(43, 23), xy(47, 49));
        line(Dim, xy(76, 23), xy(72, 49));
        gear(60, 24);
        rpmText(60, 56);
    }
    void degrees(int cx, int value, const char* label) {
        text(label, cx, 22, accent);
        numeric(value, cx - 5, 32);
        int x = cx + (value != Missing && (value >= 100 || value < 0) ? 8 : 5);
        Point v[MaxPoints] = {xy(x, 33), xy(x + 2, 33), xy(x + 2, 35), xy(x, 35), xy(x, 33)};
        stroke(White, v, 5);
        text("C", x + 6, 35, White);
    }
    void warmup() {
        ribbon();
        degrees(23, f.oil, "OIL");
        degrees(96, f.engine, "ENGINE");
        for (int s = -1; s <= 1; s += 2) {
            Point v[MaxPoints] = {xy(60 + s * 45, 50), xy(60 + s * 22, 50), xy(60 + s * 16, 44),
                                  xy(60 + s * 16, 25)};
            stroke(Dim, v, 4);
        }
        gear(60, 24);
        rpmText(60, 55);
    }
    static Point radial(int cx, int cy, int r, double a) {
        return rounded(cx + r * cos(a), cy + r * sin(a));
    }
    void ring(int cx, int cy, int r, Ink c) {
        for (int side = 0; side < 2; ++side) {
            Point v[MaxPoints];
            for (int i = 0; i <= 16; ++i) v[i] = radial(cx, cy, r, (side * 16 + i) * 3.14159265 / 16);
            stroke(c, v, 17);
        }
    }
    void dot(int x, int y, int r, Ink c) {
        Point v[12];
        for (int i = 0; i < 12; ++i) v[i] = radial(x, y, r, i * 3.14159265 / 6);
        pic.add(c, v, 12);
    }
    void meter() {
        const int cx = 32, cy = 34;
        bool lat = f.lateral != Missing, lon = f.longitudinal != Missing;
        int x = lat ? f.lateral : 0, y = lon ? f.longitudinal : 0;
        int m = int(sqrt(double(x) * x + double(y) * y));
        ring(cx, cy, 25, White);
        ring(cx, cy, 20, Dim);
        ring(cx, cy, 12, Dim);
        for (int i = 0; i < 36; ++i) {
            double a = i * 3.14159265 / 18;
            line(accent, radial(cx, cy, 25, a), radial(cx, cy, i % 9 ? 26 : 28, a));
        }
        line(lat ? White : Dim, xy(cx - 25, cy), xy(cx + 25, cy));
        line(lon ? White : Dim, xy(cx, cy - 25), xy(cx, cy + 25));
        if (lat || lon) {
            int px = cx + meterOffset(x, m) * 25 / 108, py = cy + meterOffset(y, m) * 25 / 108;
            line(Amber, xy(cx, cy), xy(px, py));
            dot(px, py, 4, Amber);
            dot(px, py, 2, White);
            int g = (m * 1000 + 4903) / 9807;
            numeric(g / 100, g >= 1000 ? 68 : 72, 13);
            rect(White, 77, 23, 2, 2);
            digit(char('0' + g / 10 % 10), 81, 13, 7, 12, White);
            digit(char('0' + g % 10), 90, 13, 7, 12, White);
        } else
            numeric(Missing, 83, 13);
        text("G", 105, 19, accent);
        if (lat != lon) text(lat ? "LAT" : "LON", 103, 8, White);
        for (int i = 0; i < 22; ++i) rect(lamp((2 * i + 1) * maximum / 44), 67 + 2 * i, 31, 1, 3);
        gear(75, 38);
        rpmText(100, 43, true);
    }
    static Point bank(int s, int d, int extra) {
        return rounded(59.5 + s * (d + 5) * .2299, (43 + d * d / 860. + 34 - d / 16. + extra) * .2299);
    }
    void shift() {
        for (int s = -1; s <= 1; s += 2) {
            for (int i = 0; i < 11; ++i) {
                int a = i * 21 + 2, b = a + 12;
                Point u = rounded(59.5 + s * (a + 5) * .2299, (43 + a * a / 860.) * .2299);
                Point v = rounded(59.5 + s * (b + 5) * .2299, (43 + b * b / 860.) * .2299);
                quad(lamp((21 - 2 * i) * maximum / 22), u, v, bank(s, b + 6, -1), bank(s, a + 6, -1));
            }
            Point path[MaxPoints];
            for (int i = 0; i <= 12; ++i) path[i] = bank(s, i * 230 / 12, 8);
            stroke(White, path, 13);
            for (int i = 0; i < 12; ++i) {
                int a = i * 230 / 12, b = (i + 1) * 230 / 12;
                int pos = maximum * (230 - (a + b) / 2) / 230;
                quad(pos <= rpm ? band(pos) : Dim, bank(s, a, 19), bank(s, b, 19), bank(s, b, 23),
                     bank(s, a, 23));
            }
            for (int i = 0; i < 3; ++i) {
                int x = 60 + s * (23 + 5 * i);
                Ink c = rpm >= red ? White : rpm >= red - 500 ? Amber : i ? Dim : accent;
                Point v[] = {xy(x, 36),         xy(x - 4 * s, 41), xy(x, 46),
                             xy(x + 2 * s, 46), xy(x - 2 * s, 41), xy(x + 2 * s, 36)};
                pic.add(c, v, 6);
            }
        }
        gear(60, 28);
        rpmText(60, 56);
    }
    // M View has a short ramp and a bend before the horizontal rail.
    static Point rail(double t, int depth) {
        double a = t < 97.36 ? .698132 : t < 156 ? (156 - t) / 84 : 0;
        double ramp = t < 97.36 ? t - 97.36 : 0;
        return rounded((152 + (t > 156 ? t - 156 : 0) + ramp * .766044 - (84 - depth) * sin(a)) * .2299,
                       (156 - ramp * .642788 - (84 - depth) * cos(a)) * .2299);
    }
    void mview() {
        int mark = rpm * 500 / maximum;
        for (int i = 0; i < 20; ++i) {
            int a = i * 25, b = a + 25;
            Ink c = maximum * (a + 12) / 500 >= red - 500 ? Amber : a < mark ? White : Dim;
            quad(c, rail(a, 7), rail(b, 7), rail(b, 18), rail(a, 18));
        }
        line(Dim, rail(mark - 5, 6), rail(mark - 5, 18));
        line(Amber, rail(mark, 6), rail(mark, 18));
        line(Dim, rail(mark + 5, 6), rail(mark + 5, 18));
        Point top[MaxPoints];
        for (int i = 0; i <= 10; ++i) top[i] = rail(i * 50, 0);
        stroke(White, top, 11);
        int interval = maximum < 4000 ? 1000 : 2000;
        for (int n = 0; n <= maximum; n += 1000) {
            int t = n * 500 / maximum;
            line(Dim, rail(t - 5, 6), rail(t - 5, 15));
            line(Dim, rail(t + 5, 6), rail(t + 5, 15));
            line(White, rail(t, 0), rail(t, 11));
            if (n % interval == 0) {
                Point pos = rail(t, 43);
                char buf[8];
                snprintf(buf, sizeof(buf), "%d", n / 1000);
                if (n < 10000) {
                    const char* path = small(buf[0]);
                    int size = 0;
                    Point pts[MaxPoints];
                    for (; *path; path += 2)
                        pts[size++] =
                            xy(clamp(pos.x, 4, 115) - 3 + 2 * (path[0] - '0'), pos.y - 3 + path[1] - '0');
                    stroke(White, pts, size);
                } else
                    text(buf, clamp(pos.x, 6, 113), pos.y - 3, White);
            }
        }
        for (int i = 0; i < 9; ++i) {
            int x = 34 + int(7.6 * i + .5), w = i == 8 ? 11 : 6;
            bool on = rpm >= (i >= 6 ? red : red - 500 + i * 500 / 6);
            Ink c = i < 6 ? Amber : Dim;
            Point v[MaxPoints] = {xy(x, 14), xy(x + 6, 8), xy(x + 6 + w - 1, 8), xy(x + w - 1, 14),
                                  xy(x, 14)};
            if (on)
                pic.add(i >= 6 ? White : c, v, 4);
            else
                stroke(c, v, 5);
        }
        char ch = mostGearLetter(f.gear);
        digit(ch, 22, 46, 23, 15, White);
    }
    bool render() {
        pic.count = 0;
        pic.failed = false;
        if (!valid(f.settings)) return false;
        switch (f.settings.layout) {
        case Classic:
            classic();
            break;
        case GMeter:
            meter();
            break;
        case Output:
            output();
            break;
        case Warmup:
            warmup();
            break;
        case Shift:
            shift();
            break;
        case MView:
            mview();
            break;
        default:
            return false;
        }
        return !pic.failed;
    }
};
} // namespace wa
} // namespace sport
