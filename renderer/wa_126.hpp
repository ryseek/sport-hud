// F30 6WA, 126 x 77 guidance pair. Keep the large readings legible even
// when the projector renders the day palette as shades of amber.
#pragma once
#include "wa_dials.hpp"

namespace sport {
namespace wa {
struct Dial126 : Dial {
    enum { Width = 126, Height = 77 };
    Dial126(Picture& p, const Frame& frame) : Dial(p, frame) {}

    static Point at(int x, int y) { return {uint8_t(x), uint8_t(y)}; }
    void box(Ink c, int x, int y, int w, int h) {
        if (w > 0 && h > 0) quad(c, at(x, y), at(x + w - 1, y), at(x + w - 1, y + h - 1), at(x, y + h - 1));
    }
    template <unsigned N> void glyph(const Point (&path)[N], int x, int y, int w, int h, Ink c) {
        static_assert(N <= MaxPoints, "A numeral needs to fit one polygon");
        Point points[N];
        for (unsigned j = 0; j < N; ++j)
            points[j] = at(x + (path[j].x * (w - 1) + 6) / 12, y + (path[j].y * (h - 1) + 10) / 20);
        pic.add(c, points, N);
    }
    // Condensed numerals. Keep the verticals slightly heavier than the
    // diagonals, with open counters to survive optical bloom.
    void figure(char key, int x, int y, int w, int h, Ink c = White) {
        switch (key) {
        case '0': {
            static const Point p[] = {{4, 0},   {8, 0},  {11, 2}, {12, 5}, {12, 15}, {11, 18},
                                      {8, 20},  {4, 20}, {1, 18}, {0, 15}, {0, 5},   {1, 2},
                                      {4, 0},   {4, 2},  {2, 5},  {2, 15}, {4, 18},  {8, 18},
                                      {10, 15}, {10, 5}, {8, 2},  {4, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case '1': {
            static const Point p[] = {{2, 4}, {7, 0}, {8, 0}, {8, 20}, {6, 20}, {6, 4}, {2, 7}};
            return glyph(p, x, y, w, h, c);
        }
        case '2': {
            static const Point p[] = {{0, 2},  {4, 0},  {8, 0},   {11, 2},  {12, 4}, {12, 6},
                                      {11, 9}, {3, 18}, {12, 18}, {12, 20}, {0, 20}, {0, 18},
                                      {9, 7},  {9, 4},  {8, 2},   {4, 2},   {0, 5}};
            return glyph(p, x, y, w, h, c);
        }
        case '3': {
            static const Point p[] = {{0, 1},   {4, 0},   {8, 0},   {11, 2},  {12, 4}, {12, 7}, {10, 10},
                                      {12, 13}, {12, 16}, {11, 18}, {8, 20},  {4, 20}, {0, 19}, {0, 16},
                                      {4, 18},  {8, 18},  {10, 16}, {10, 13}, {8, 11}, {4, 11}, {4, 9},
                                      {8, 9},   {10, 7},  {10, 4},  {8, 2},   {4, 2},  {0, 4}};
            return glyph(p, x, y, w, h, c);
        }
        case '4': {
            static const Point p[] = {{7, 0},   {10, 0}, {10, 13}, {12, 13}, {12, 15}, {10, 15},
                                      {10, 20}, {8, 20}, {8, 15},  {0, 15},  {0, 13},  {7, 0},
                                      {8, 3},   {3, 13}, {8, 13},  {8, 3}};
            return glyph(p, x, y, w, h, c);
        }
        case '5': {
            static const Point p[] = {{1, 0},   {12, 0},  {12, 2},  {3, 2},   {3, 8},  {8, 8},  {11, 10},
                                      {12, 12}, {12, 16}, {11, 18}, {8, 20},  {4, 20}, {0, 19}, {0, 16},
                                      {4, 18},  {8, 18},  {10, 16}, {10, 12}, {8, 10}, {1, 10}};
            return glyph(p, x, y, w, h, c);
        }
        case '6': {
            static const Point p[] = {{4, 8},  {8, 8},   {11, 10}, {12, 12}, {12, 16}, {11, 18},
                                      {8, 20}, {4, 20},  {1, 18},  {0, 15},  {0, 7},   {1, 4},
                                      {3, 1},  {6, 0},   {11, 0},  {11, 2},  {6, 2},   {3, 4},
                                      {2, 9},  {4, 8},   {4, 10},  {2, 12},  {2, 16},  {4, 18},
                                      {8, 18}, {10, 16}, {10, 12}, {8, 10},  {4, 10}};
            return glyph(p, x, y, w, h, c);
        }
        case '7': {
            static const Point p[] = {{0, 0}, {12, 0}, {12, 3}, {5, 20}, {2, 20}, {9, 2}, {0, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case '8': {
            static const Point p[] = {{4, 0},   {8, 0},   {11, 2}, {12, 4}, {12, 7}, {10, 10}, {12, 13},
                                      {12, 16}, {11, 18}, {8, 20}, {4, 20}, {1, 18}, {0, 16},  {0, 13},
                                      {2, 10},  {0, 7},   {0, 4},  {1, 2},  {4, 0},  {4, 2},   {2, 4},
                                      {2, 7},   {4, 9},   {4, 11}, {2, 13}, {2, 16}, {4, 18},  {8, 18},
                                      {10, 16}, {10, 13}, {8, 11}, {4, 11}, {4, 9},  {8, 9},   {10, 7},
                                      {10, 4},  {8, 2},   {4, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case '9': {
            static const Point p[] = {
                {8, 12},  {4, 12},  {1, 10}, {0, 8},  {0, 4},  {1, 2},  {4, 0},  {8, 0},  {11, 2},  {12, 5},
                {12, 13}, {11, 16}, {9, 19}, {6, 20}, {1, 20}, {1, 18}, {6, 18}, {9, 16}, {10, 11}, {8, 12},
                {8, 10},  {10, 8},  {10, 4}, {8, 2},  {4, 2},  {2, 4},  {2, 8},  {4, 10}, {8, 10}};
            return glyph(p, x, y, w, h, c);
        }
        case 'D': {
            static const Point p[] = {{0, 0},  {7, 0},   {10, 2}, {12, 5}, {12, 15}, {10, 18},
                                      {7, 20}, {0, 20},  {0, 0},  {2, 2},  {2, 18},  {7, 18},
                                      {9, 16}, {10, 14}, {10, 6}, {9, 4},  {7, 2},   {2, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case 'P': {
            static const Point p[] = {{0, 0},  {8, 0},  {11, 2}, {12, 4}, {12, 8}, {11, 10}, {8, 12},
                                      {2, 12}, {2, 20}, {0, 20}, {0, 0},  {2, 2},  {2, 10},  {7, 10},
                                      {9, 9},  {10, 7}, {10, 5}, {9, 3},  {7, 2},  {2, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case 'N': {
            static const Point p[] = {{0, 0},   {2, 0},   {10, 15}, {10, 0}, {12, 0},
                                      {12, 20}, {10, 20}, {2, 5},   {2, 20}, {0, 20}};
            return glyph(p, x, y, w, h, c);
        }
        case 'R': {
            static const Point p[] = {{0, 0},  {8, 0},   {11, 2}, {12, 4}, {12, 8}, {11, 10},
                                      {8, 12}, {12, 20}, {9, 20}, {5, 12}, {2, 12}, {2, 20},
                                      {0, 20}, {0, 0},   {2, 2},  {2, 10}, {7, 10}, {9, 9},
                                      {10, 7}, {10, 5},  {9, 3},  {7, 2},  {2, 2}};
            return glyph(p, x, y, w, h, c);
        }
        case '-':
            box(c, x, y + h / 2 - 1, w, 3);
            return;
        default:
            pic.failed = true;
            return;
        }
    }
    void value(int v, int center, int top, int span, int height, int width) {
        char buf[12];
        if (v == Missing) {
            figure('-', center - width / 2, top, width, height);
            return;
        }
        int n = snprintf(buf, sizeof(buf), "%d", v);
        if (n < 1 || n >= int(sizeof(buf))) {
            pic.failed = true;
            return;
        }
        int gap = n > 3 ? 2 : 3;
        width = clamp((span + gap) / n - gap, 1, width);
        int left = center - ((width + gap) * n - gap) / 2;
        for (int i = 0; i < n; ++i) figure(buf[i], left + i * (width + gap), top, width, height);
    }
    // A filled, two-pixel alphabet with open counters. One polygon per letter.
    static const char* letter(char ch) {
        switch (ch) {
        case 'A':
            return "0902204062695956161909021214545241211202";
        case 'C':
            return "602002072969682817122161";
        case 'E':
            return "600009696818155554141161";
        case 'G':
            return "60200207296964343555582817122161";
        case 'I':
            return "005051313858590908282101";
        case 'L':
            return "001018686909";
        case 'M':
            return "090010345060695953361319";
        case 'N':
            return "09001056506069591319";
        case 'O':
            return "204062674929070220211217284857524121";
        case 'P':
            return "0050616556161909001114545111";
        case 'R':
            return "0050616445695935151909001114545111";
        case 'S':
            return "60100104155558080959686554141161";
        case 'T':
            return "0060614149292101";
        case 'W':
            return "001017345750606959361909";
        case 'k':
            return "001015436335694926171909";
        case 'm':
            return "09035364695954343929241419";
        case 'o':
            return "1030414334140301101113333111";
        default:
            return 0;
        }
    }
    void label(const char* s, int cx, int y, Ink c) {
        int x = cx - (int(strlen(s)) * 9 - 2) / 2;
        for (; *s; ++s, x += 9) {
            if (*s == ' ') continue;
            const char* pts = letter(*s);
            if (!pts) {
                pic.failed = true;
                return;
            }
            Point v[MaxPoints];
            int n = 0;
            for (; *pts; pts += 2) {
                if (n == MaxPoints || !pts[1]) {
                    pic.failed = true;
                    return;
                }
                v[n++] = at(x + pts[0] - '0', y + pts[1] - '0');
            }
            pic.add(c, v, n);
        }
    }
    void rpmRow(int y) {
        value(f.rpm, 45, y, 64, 19, 12);
        label("RPM", 94, y + 6, accent);
    }
    // Keep Classic's 62.6-degree sweep and common centre for the lamps,
    // rail and RPM band. Radii are in native pixels, outer edge first at 120.
    static Point sectorPoint(double t, int r) {
        double angle = (t - .5) * 1.092576;
        return at(int(63 + r * sin(angle)), int(122.5 - r * cos(angle)));
    }
    void sector(double begin, double end, int inner, int outer, Ink c) {
        if (end <= begin) return;
        Point v[34];
        int steps = 1 + int(15 * (end - begin));
        for (int i = 0; i <= steps; ++i) {
            double t = begin + (end - begin) * i / steps;
            v[i] = sectorPoint(t, inner);
            v[2 * steps + 1 - i] = sectorPoint(t, outer);
        }
        pic.add(c, v, 2 * steps + 2);
    }
    void classic() {
        for (int i = 0; i < 8; ++i) {
            double a = (i + .07) / 8, b = (i + .93) / 8;
            int pos = (2 * i + 1) * maximum / 16;
            if (rpm >= pos) {
                sector(a, b, 116, 120, lamp(pos));
            } else {
                // Inactive cells have an open centre even in the night palette.
                double l = a + .009, r = b - .009;
                Point v[] = {sectorPoint(a, 116), sectorPoint(b, 116), sectorPoint(b, 120),
                             sectorPoint(a, 120), sectorPoint(a, 116), sectorPoint(l, 117),
                             sectorPoint(l, 119), sectorPoint(r, 119), sectorPoint(r, 117),
                             sectorPoint(l, 117)};
                pic.add(pos >= red ? Amber : Dim, v, 10);
            }
        }
        // Inclusive radii. Leave three unlit pixels between the lamps,
        // two-pixel rail and six-pixel RPM band at the crown.
        const int gap = 3;
        const int rail = 116 - gap - 1;
        const int band = rail - 2 - gap;
        sector(0, 1, band - 5, band, Dim);
        sector(0, double(rpm) / maximum, band - 5, band, accent);
        sector(double(red - 500) / maximum, 1, band - 5, band, Amber);
        sector(0, 1, rail - 1, rail, White);
        for (int i = 1; i < 8; ++i) {
            double t = i / 8.;
            int pos = i * maximum / 8;
            sector(t - .004, t + .004, band - 3, band, rpm >= pos && pos < red - 500 ? Dim : White);
        }
        figure(mostGearLetter(f.gear), 50, 32, 26, 43);
    }
    // The HUD samples the outline at the native pixel grid. Use filled
    // annular sectors rather than single-pixel line segments.
    static Point orbit(int r, int i) {
        double a = i * 3.141592653589793 / 16.;
        return at(int(32.5 + r * cos(a)), int(38.5 + r * sin(a)));
    }
    void meter() {
        bool lat = f.lateral != Missing, lon = f.longitudinal != Missing;
        int x = lat ? f.lateral : 0, y = lon ? f.longitudinal : 0;
        int m = int(sqrt(double(x) * x + double(y) * y));
        box(lat ? Dim : Amber, 2, 37, 61, 3);
        box(lon ? Dim : Amber, 31, 8, 3, 61);
        for (int k = 0; k < 32; k += 16) {
            Point poly[34];
            for (int i = 0; i <= 16; ++i) {
                poly[i] = orbit(31, k + i);
                poly[33 - i] = orbit(29, k + i);
            }
            pic.add(accent, poly, 34);
        }
        for (int i = 0; i < 32; i += 4) {
            int edge = i % 8 ? 26 : 24;
            Point a = orbit(edge, i), b = orbit(30, i);
            int dx = (i + 4) % 16 < 8 ? 0 : 1, dy = 1 - dx;
            quad(accent, at(a.x - dx, a.y - dy), at(b.x - dx, b.y - dy), at(b.x + dx, b.y + dy),
                 at(a.x + dx, a.y + dy));
        }
        if (lat || lon) {
            int dx = meterOffset(x, m) * 25 / 108, dy = meterOffset(y, m) * 25 / 108;
            if (dx || dy) {
                int ox = dx * dx > dy * dy ? 0 : 1, oy = 1 - ox;
                quad(lit, at(32 - ox, 38 - oy), at(32 + dx - ox, 38 + dy - oy),
                     at(32 + dx + ox, 38 + dy + oy), at(32 + ox, 38 + oy));
            }
            dot(32 + dx, 38 + dy, 6, Amber);
            dot(32 + dx, 38 + dy, 3, White);
            int g = (m * 1000 + 4903) / 9807;
            value(g / 100, 75, 5, 14, 22, 11);
            box(White, 83, 23, 4, 4);
            figure('0' + g / 10 % 10, 89, 5, 11, 22);
            figure('0' + g % 10, 103, 5, 11, 22);
        } else
            value(Missing, 92, 5, 40, 22, 16);
        label("G", 121, 17, accent);
        int start = lat != lon ? 97 : 68;
        box(Dim, start, 33, 124 - start, 4);
        box(lit, start, 33, (124 - start) * rpm / maximum, 4);
        if (lat != lon) label(lat ? "LAT" : "LON", 81, 30, accent);
        figure(mostGearLetter(f.gear), 68, 43, 17, 31);
        value(f.rpm, 106, 43, 37, 16, 9);
        label("RPM", 106, 64, accent);
    }
    void twin(bool oil) {
        if (oil) {
            label("OIL", 19, 2, accent);
            label("oC", 44, 2, accent);
            label("ENG", 83, 2, accent);
            label("oC", 108, 2, accent);
        } else {
            label("Nm", 30, 2, accent);
            label("EST", 83, 2, accent);
            label("kW", 108, 2, accent);
        }
        int product = f.rpm == Missing || f.torque == Missing ? 0 : f.rpm * f.torque;
        int kw = f.rpm == Missing || f.torque == Missing ? Missing
                                                         : (product + (product < 0 ? -4775 : 4775)) / 9550;
        value(oil ? f.oil : f.torque, 30, 15, 58, 25, 15);
        value(oil ? f.engine : kw, 96, 15, 58, 25, 15);
        box(Dim, 62, 3, 2, 36);
        for (int i = 0; i < 10; ++i) {
            int x = 3 + i * 12;
            quad(lamp((2 * i + 1) * maximum / 20), at(x, 49), at(x + 3, 44), at(x + 11, 44), at(x + 8, 49));
        }
        figure(mostGearLetter(f.gear), 6, 54, 14, 22);
        value(f.rpm, 60, 55, 60, 20, 12);
        label("RPM", 106, 63, accent);
    }
    void shift() {
        for (int i = 0; i < 6; ++i) {
            Ink color = lamp((2 * i + 1) * maximum / 12);
            for (int side = -1; side <= 1; side += 2) {
                int x = side < 0 ? 6 + i * 8 : 119 - i * 8;
                int top = 22 - i * 4 + (color == Dim ? 5 : 0);
                int bottom = 36 - i * 4;
                quad(color, at(x, top), at(x + 5 * side, top + 3), at(x + 5 * side, bottom + 3),
                     at(x, bottom));
            }
        }
        Ink c = rpm >= red ? White : rpm >= red - 500 ? Amber : accent;
        for (int s = -1; s <= 1; s += 2) {
            int x = s < 0 ? 33 : 92;
            Point v[] = {at(x, 32),         at(x + 6 * s, 32), at(x - 2 * s, 42),
                         at(x + 6 * s, 52), at(x, 52),         at(x - 8 * s, 42)};
            pic.add(c, v, 6);
        }
        figure(mostGearLetter(f.gear), 51, 10, 24, 43);
        rpmRow(57);
    }
    static Point railPoint(int x, int offset) {
        // A quadratic joins the ramp at x=12 and levels off at x=44.
        // The fill, marker and ticks all follow the same rounded profile.
        int d = x < 44 ? 44 - x : 0;
        int rise = x < 12 ? 23 - (5 * (x - 1) + 3) / 6 : (d * d + 37) / 75;
        return at(x, 13 + rise + offset);
    }
    void railStrip(int left, int right, int y, int depth, Ink c) {
        if (right <= left) return;
        // Clip the bend to this interval and mirror its edge in one polygon.
        Point v[MaxPoints];
        int n = 0;
        v[n++] = railPoint(left, y);
        for (int x = 12; x <= 44; x += 4)
            if (left < x && x < right) v[n++] = railPoint(x, y);
        v[n++] = railPoint(right, y);
        for (int i = 0; i < n; ++i) v[2 * n - 1 - i] = at(v[i].x, v[i].y + depth);
        pic.add(c, v, 2 * n);
    }
    void mview() {
        int mark = 1 + 123 * rpm / maximum;
        int warning = 1 + 123 * (red - 500) / maximum;
        // Keep the warning zone dark behind the moving index. A thin amber
        // edge marks its start even when the projector renders white as amber.
        railStrip(1, 124, 0, 9, Dim);
        railStrip(1, clamp(mark - 5, 1, warning), 0, 9, accent);
        railStrip(warning, 124, 0, 1, Amber);
        railStrip(clamp(mark - 2, 1, 122), clamp(mark + 1, 3, 124), -2, 12, White);
        for (int i = 0; i < 7; ++i) {
            int x = 39 + i * 12;
            bool on = rpm >= red - 500 + (i + 1) * 500 / 7;
            quad(on ? (i == 6 ? White : lit) : Dim, at(x, 8), at(x + 4, 1), at(x + 12, 1), at(x + 8, 8));
        }
        // Up to four intervals. Leave room above the gear at y=41.
        int interval = maximum <= 4000 ? 1000 : maximum <= 8000 ? 2000 : 3000;
        for (int n = 0; n <= maximum; n += interval) {
            int x = 1 + 123 * n / maximum;
            int y = railPoint(x, 13).y;
            box(White, clamp(x - 1, 1, 122), y - 5, 3, 3);
            // Inset the first nonzero label enough to clear the sloped rail.
            int labelX = n ? clamp(x, 35, n >= 10000 ? 115 : 119) : 6;
            value(n / 1000, labelX, railPoint(n ? labelX : x, 13).y, 20, 12, 8);
        }
        figure(mostGearLetter(f.gear), 17, 41, 23, 35);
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
            twin(false);
            break;
        case Warmup:
            twin(true);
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
