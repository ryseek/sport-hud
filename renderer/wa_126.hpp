// F30 6WA, 126 x 77 guidance pair. The calibration chart fits 120 x 72 too.
#pragma once
#include "wa_dials.hpp"

namespace sport {
namespace wa {
struct Dial126 : Dial {
    // The reported buffer extends beyond the field visible in F30 photos.
    // Keep an asymmetric inset. Reflow the artwork at integer coordinates
    // so the narrow strokes and counters survive the terminal's rasterizer.
    enum { Width = 126, Height = 77, Left = 2, Right = 115, Top = 1, Bottom = 65 };
    // M Power pairs white readings with orange units. White favors white
    // throughout, while Amber reverses the foreground and label colors.
    const Ink units;
    Dial126(Picture& p, const Frame& frame)
        : Dial(p, frame), units(frame.settings.color == 0 ? Amber : White) {}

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
    void figure(char key, int x, int y, int w, int h) {
        const Ink c = accent;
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
    void label(const char* s, int cx, int y) {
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
            pic.add(units, v, n);
        }
    }
    // The F30 icon palette has no pure yellow or red. Use its lighter
    // orange at caution and the deeper orange at the configured redline.
    Ink rpmInk(int pos) const { return pos >= red ? Amber : pos >= red - 500 ? Ink(11) : White; }
    Ink lamp(int pos) const { return rpm >= pos && rpm > 0 ? rpmInk(pos) : Dim; }
    void rpmNumber(int center, int top, int span, int h, int w) {
        const Ink saved = accent;
        accent = rpmInk(rpm);
        value(f.rpm, center, top, span, h, w);
        accent = saved;
    }
    void rpmRow() {
        rpmNumber(43, 48, 62, 15, 12);
        label("RPM", 91, 52);
    }
    // Keep Classic's 62.6-degree sweep and common centre for the lamps,
    // rail and RPM band. Radii are in native pixels, outer edge first at 109.
    static Point sectorPoint(double t, double r, double centerY = 110.5) {
        double angle = (t - .5) * 1.092576;
        return at(int(59 + r * sin(angle)), int(centerY - r * cos(angle)));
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
    // Both upper banks are shift warnings. The first six lamps fill
    // across the final 500 RPM before the red band, then the end bank
    // lights together. Only the lower gauge tracks the full RPM range.
    enum { WarningLamps = 6, ClassicLamps = 8, MLamps = 9 };
    bool shiftLightOn(int i) const {
        return rpm >= (i < WarningLamps ? red - 500 + i * 500 / WarningLamps : red);
    }
    static Ink shiftInk(int i) { return i < WarningLamps ? Ink(11) : Amber; }
    // The white fill meets the fixed warning colours here. Carry its
    // leading edge through both zones so RPM stays readable past red.
    void classicIndex(bool hybrid) {
        if (rpm < red - 500) return;
        const double t = double(rpm) / maximum;
        const double a = t - .012, b = t + .012;
        const int base = hybrid ? 93 : 89;
        const int rim = hybrid ? 100 : 96;
        const double y = hybrid ? 114 : 110.5;
        quad(hybrid ? Ink(6) : White, sectorPoint(a, base, y), sectorPoint(a, rim, y),
             sectorPoint(b, rim, y), sectorPoint(b, base, y));
    }
    void classic() {
        for (int i = 0; i < ClassicLamps; ++i) {
            double a = (i + .07) / 8, b = (i + .93) / 8;
            if (shiftLightOn(i)) {
                sector(a, b, 104, 109, shiftInk(i));
            } else {
                // Inactive cells have an open centre even in the night palette.
                double l = a + .009, r = b - .009;
                Point v[] = {sectorPoint(a, 104), sectorPoint(b, 104), sectorPoint(b, 109),
                             sectorPoint(a, 109), sectorPoint(a, 104), sectorPoint(l, 105),
                             sectorPoint(l, 108), sectorPoint(r, 108), sectorPoint(r, 105),
                             sectorPoint(l, 105)};
                pic.add(shiftInk(i), v, 10);
            }
        }
        // Inclusive radii. Leave three unlit pixels between the lamps,
        // two-pixel rail and six-pixel RPM band at the crown.
        const int gap = 3;
        const int rail = 104 - gap - 1;
        const int band = rail - 2 - gap;
        sector(0, 1, band - 5, band, Dim);
        sector(0, double(rpm) / maximum, band - 5, band, White);
        sector(double(red - 500) / maximum, double(red) / maximum, band - 5, band, Ink(11));
        sector(double(red) / maximum, 1, band - 5, band, Amber);
        sector(0, 1, rail - 1, rail, White);
        for (int i = 1; i < 8; ++i) {
            double t = i / 8.;
            int pos = i * maximum / 8;
            sector(t - .004, t + .004, band - 3, band, rpm >= pos && pos < red - 500 ? Dim : White);
        }
        classicIndex(false);
        figure(mostGearLetter(f.gear), 47, 26, 24, 37);
    }
    // The HUD samples the outline at the native pixel grid. Use filled
    // annular sectors rather than single-pixel line segments.
    static Point orbit(int r, int i) {
        double a = i * 3.141592653589793 / 16.;
        return at(int(30.5 + r * cos(a)), int(33.5 + r * sin(a)));
    }
    void meter() {
        bool lat = f.lateral != Missing, lon = f.longitudinal != Missing;
        int x = lat ? f.lateral : 0, y = lon ? f.longitudinal : 0;
        int m = int(sqrt(double(x) * x + double(y) * y));
        box(lat ? Dim : Amber, 3, 32, 55, 3);
        box(lon ? Dim : Amber, 29, 6, 3, 55);
        int start = lat != lon ? 90 : 62;
        int span = Right + 1 - start;
        int edge = span * rpm / maximum;
        box(Dim, start + edge, 27, span - edge, 4);
        for (int k = 0; k < 32; k += 16) {
            Point poly[34];
            for (int i = 0; i <= 16; ++i) {
                poly[i] = orbit(28, k + i);
                poly[33 - i] = orbit(26, k + i);
            }
            pic.add(accent, poly, 34);
        }
        for (int i = 0; i < 32; i += 4) {
            int edge = i % 8 ? 23 : 21;
            Point a = orbit(edge, i), b = orbit(27, i);
            int dx = (i + 4) % 16 < 8 ? 0 : 1, dy = 1 - dx;
            quad(accent, at(a.x - dx, a.y - dy), at(b.x - dx, b.y - dy), at(b.x + dx, b.y + dy),
                 at(a.x + dx, a.y + dy));
        }
        if (lat || lon) {
            int dx = meterOffset(x, m) * 22 / 108, dy = meterOffset(y, m) * 22 / 108;
            if (dx || dy) {
                int ox = dx * dx > dy * dy ? 0 : 1, oy = 1 - ox;
                quad(lit, at(30 - ox, 33 - oy), at(30 + dx - ox, 33 + dy - oy),
                     at(30 + dx + ox, 33 + dy + oy), at(30 + ox, 33 + oy));
            }
            dot(30 + dx, 33 + dy, 6, Amber);
            dot(30 + dx, 33 + dy, 3, White);
            int g = (m * 1000 + 4903) / 9807;
            value(g / 100, 67, 3, 11, 20, 11);
            box(accent, 74, 20, 3, 3);
            figure('0' + g / 10 % 10, 79, 3, 11, 20);
            figure('0' + g % 10, 92, 3, 11, 20);
        } else
            value(Missing, 82, 3, 40, 20, 16);
        figure(mostGearLetter(f.gear), 62, 37, 16, 26);
        label("G", 111, 13);
        label("RPM", 98, 53);
        if (lat != lon) label(lat ? "LAT" : "LON", 74, 24);
        int warning = span * (red - 500) / maximum, limit = span * red / maximum;
        box(White, start, 27, clamp(edge, 0, warning), 4);
        box(Ink(11), start + warning, 27, clamp(edge, warning, limit) - warning, 4);
        box(Amber, start + limit, 27, edge - limit, 4);
        rpmNumber(98, 37, 36, 16, 9);
    }
    void twin(bool oil) {
        if (oil) {
            label("OIL", 16, 1);
            label("oC", 41, 1);
            label("ENG", 78, 1);
            label("oC", 103, 1);
        } else {
            label("Nm", 28, 1);
            label("kW", 89, 1);
        }
        int product = f.rpm == Missing || f.torque == Missing ? 0 : f.rpm * f.torque;
        int kw = f.rpm == Missing || f.torque == Missing ? Missing
                                                         : (product + (product < 0 ? -4775 : 4775)) / 9550;
        value(oil ? f.oil : f.torque, 28, 13, 52, 21, 15);
        value(oil ? f.engine : kw, 89, 13, 52, 21, 15);
        box(Dim, 58, 2, 2, 32);
        for (int i = 0; i < 10; ++i) {
            int x = 4 + i * 11;
            quad(lamp((2 * i + 1) * maximum / 20), at(x, 41), at(x + 3, 36), at(x + 10, 36), at(x + 7, 41));
        }
        gearAndRpm(45, 18);
        label("RPM", 101, 50);
    }
    void gearAndRpm(int top, int height) {
        const Ink saved = accent;
        accent = f.settings.color == 0 && rpm < red - 500 ? Amber : White;
        figure(mostGearLetter(f.gear), 3, top, 14, height);
        accent = saved;
        rpmNumber(57, top, 56, height, 12);
    }
    void shift() {
        for (int i = 0; i < 6; ++i) {
            Ink color = lamp((2 * i + 1) * maximum / 12);
            for (int side = -1; side <= 1; side += 2) {
                int x = side < 0 ? 7 + i * 7 : 110 - i * 7;
                int top = 20 - (i * 7 + 1) / 2 + (color == Dim ? 4 : 0);
                int bottom = 32 - (i * 7 + 1) / 2;
                quad(color, at(x, top), at(x + 5 * side, top + 3), at(x + 5 * side, bottom + 3),
                     at(x, bottom));
            }
        }
        Ink c = rpmInk(rpm);
        for (int s = -1; s <= 1; s += 2) {
            int x = s < 0 ? 31 : 86;
            Point v[] = {at(x, 28),         at(x + 6 * s, 28), at(x - 2 * s, 36),
                         at(x + 6 * s, 45), at(x, 45),         at(x - 8 * s, 36)};
            pic.add(c, v, 6);
        }
        figure(mostGearLetter(f.gear), 47, 6, 24, 40);
        rpmRow();
    }
    static Point railPoint(int x, int offset) {
        // A quadratic joins the ramp at x=12 and levels off at x=44.
        // The fill, marker and ticks all follow the same rounded profile.
        int d = x < 44 ? 44 - x : 0;
        int rise = x < 12 ? 22 - (5 * (x - Left) + 3) / 6 : (d * d + 37) / 75;
        return at(x, 11 + rise + offset);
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
        int mark = Left + (Right - Left) * rpm / maximum;
        int warning = Left + (Right - Left) * (red - 500) / maximum;
        // Keep the warning zone dark behind the moving index. A thin amber
        // edge marks its start even when the projector renders white as amber.
        railStrip(Left, Right, 0, 8, Dim);
        railStrip(Left, clamp(mark - 5, Left, warning), 0, 8, White);
        railStrip(warning, Left + (Right - Left) * red / maximum, 0, 1, Ink(11));
        railStrip(Left + (Right - Left) * red / maximum, Right, 0, 1, Amber);
        railStrip(clamp(mark - 2, Left, Right - 2), clamp(mark + 1, Left + 2, Right), -2, 11, White);
        for (int i = 0; i < MLamps; ++i) {
            int x = 35 + i * 8, w = i == MLamps - 1 ? 11 : 5;
            // The terminal also paints polygon edges. Retrace the
            // perimeter for a one-pixel outline and a clear centre.
            Point cell[10] = {at(x, 7), at(x + 5, 2), at(x + w + 5, 2), at(x + w, 7), at(x, 7)};
            if (shiftLightOn(i))
                pic.add(shiftInk(i), cell, 4);
            else
                hairline(shiftInk(i), cell, 5);
        }
        // Up to four intervals. Leave room above the gear at y=37.
        int interval = maximum <= 4000 ? 1000 : maximum <= 8000 ? 2000 : 3000;
        for (int n = 0; n <= maximum; n += interval) {
            int x = Left + (Right - Left) * n / maximum;
            int y = railPoint(x, 12).y;
            box(White, clamp(x - 1, Left, Right - 2), y - 5, 3, 3);
            // Inset the first nonzero label enough to clear the sloped rail.
            int labelX = n ? clamp(x, 35, n >= 10000 ? 106 : 111) : 7;
            value(n / 1000, labelX, railPoint(n ? labelX : x, 12).y, 20, 11, 8);
        }
        figure(mostGearLetter(f.gear), 16, 37, 21, 26);
    }
    // Keep numbers on the factory navigation ink (4), independent of Accent.
    // Draw them first so even the zero swatch gets an explicit colour change.
    // The usual day/night remapping in render() must not touch these raw IDs.
    static void calibration(Picture& picture, bool shield = false) {
        const Frame reference = emptyFrame(diesel());
        Dial126 chart(picture, reference);
        picture.count = 0;
        picture.failed = false;
        if (shield) chart.box(Ink(9), 0, 0, Width, Height);
        for (int id = 0; id < 12; ++id) chart.value(id, 11 + 19 * (id % 6), 19 + 34 * (id / 6), 17, 13, 9);
        for (int id = 0; id < 12; ++id) chart.box(Ink(id), 4 + 19 * (id % 6), 2 + 34 * (id / 6), 15, 15);
    }

    bool render(bool shield = false) {
        pic.count = 0;
        pic.failed = false;
        if (!valid(f.settings)) return false;
        // Mask a retained picture inside our own icon. Native terminals
        // already hide it with their blank pixel. Never hide a picture
        // handle that a different producer could have acquired on Stop.
        if (shield) box(Ink(9), 0, 0, Width, Height);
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
        mapInks();
        return !pic.failed;
    }
    void mapInks() {
        // On this F30 palette, index 4 follows the factory day/night tint.
        // Corrected CT-M-01 calibration shows 6 stays white by day and
        // night. Index 7 reveals the surface behind the glyph.
        // Translate here so both buffers and duplicate detection see the
        // actual indices. The other 6WA profiles and 6WB keep their palette.
        for (unsigned i = 0; i < pic.count; ++i) {
            uint8_t& ink = pic.shapes[i].ink;
            if (ink == White)
                ink = 6;
            else if (ink == Amber)
                ink = 5;
        }
    }
};
} // namespace wa
} // namespace sport
