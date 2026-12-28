// F-series 6WB draws a fixed bitmap behind a pair of guidance icon buffers.
// Build the moving parts from the same shapes and fonts as 6WA.
#pragma once
#include "wa_dials.hpp"
#include <stdlib.h>

namespace sport {
namespace wb {
using namespace wa;

inline bool sameBackground(const Frame& a, const Frame& b) {
    const Settings& x = a.settings;
    const Settings& y = b.settings;
    return x.layout == y.layout && x.color == y.color && x.brightness == y.brightness &&
           x.scale.maximum == y.scale.maximum && x.scale.red == y.scale.red &&
           (x.layout != GMeter || ((a.lateral == Missing) == (b.lateral == Missing) &&
                                   (a.longitudinal == Missing) == (b.longitudinal == Missing)));
}

struct Overlay : Dial {
    Overlay(Picture& p, const Frame& f) : Dial(p, f) {}
    // Allow a wider glyph than on 6WA. Very narrow counters in a zero or
    // eight can disappear when the cluster fills the polygon.
    void rpmDigits(int center, int top) {
        char digits[12];
        int n = snprintf(digits, sizeof(digits), "%d", f.rpm);
        int width = n > 4 ? 6 : 7;
        int left = center - ((width + 1) * n - 1) / 2;
        for (int i = 0; i < n; ++i) digit(digits[i], left + i * (width + 1), top, width, 12, White);
    }
    void lamps() {
        double end = double(rpm) / maximum;
        const double caution = double(red - 500) / maximum;
        arc(0, end < caution ? end : caution, 95, 99, accent, 15);
        for (int j = 0; j < 8; ++j) {
            int pos = (2 * j + 1) * maximum / 16;
            if (rpm >= pos) arc((j + .08) / 8, (j + .92) / 8, 104, 107, pos >= red ? White : lit, 3);
        }
    }
    void acceleration() {
        bool lat = f.lateral != Missing, lon = f.longitudinal != Missing;
        if (!lat && !lon) {
            numeric(Missing, 83, 13);
            return;
        }
        int x = lat ? f.lateral : 0, y = lon ? f.longitudinal : 0;
        int m = int(sqrt(double(x) * x + double(y) * y));
        int px = 32 + meterOffset(x, m) * 25 / 108, py = 34 + meterOffset(y, m) * 25 / 108;
        if (px != 32 || py != 34) {
            int dx = abs(py - 34) > abs(px - 32), dy = 1 - dx;
            quad(Amber, xy(32, 34), xy(px, py), xy(px + dx, py + dy), xy(32 + dx, 34 + dy));
        }
        dot(px, py, 4, Amber);
        dot(px, py, 2, White);
        int g = (m * 1000 + 4903) / 9807;
        numeric(g / 100, g >= 1000 ? 68 : 72, 13);
        rect(White, 77, 23, 2, 2);
        digit(char('0' + g / 10 % 10), 81, 13, 7, 12, White);
        digit(char('0' + g % 10), 90, 13, 7, 12, White);
    }
    void bankFill(int side, bool inner) {
        if (!rpm) return;
        Point points[22];
        for (int i = 0; i <= 10; ++i) {
            double d = 230. - (230. * rpm / maximum) * i / 10;
            double y = 43 + d * d / 860, h = 34 - d / 16;
            if (inner) y += h + 17;
            points[i] = rounded((261 + side * (d + 5)) * 120. / 522, y * 72. / 313);
            points[21 - i] = rounded((261 + side * (d + 5 + (inner ? 0 : h / 4))) * 120. / 522,
                                     (y + (inner ? 8 : h)) * 72. / 313);
        }
        pic.add(inner ? White : lit, points, 22);
    }
    void railFill() {
        const double mark = 500. * rpm / maximum;
        const double stop = 500. * (red - 500) / maximum;
        const double end = mark < stop ? mark : stop;
        // Follow the bend. Leave the fixed warning region visible.
        if (end > 0) {
            Point points[36];
            for (int i = 0; i <= 17; ++i) {
                points[i] = rail(end * i / 17, 7);
                points[35 - i] = rail(end * i / 17, 18);
            }
            pic.add(White, points, 36);
        }
        Point a = rail(mark, 6), b = rail(mark, 18);
        quad(Amber, xy(a.x - 1, a.y), xy(a.x + 1, a.y), xy(b.x + 1, b.y + 1), xy(b.x - 1, b.y + 1));
        for (int i = 0; i < 9; ++i) {
            if (rpm < (i >= 6 ? red : red - 500 + i * 500 / 6)) continue;
            int x = 34 + int(7.6 * i + .5), w = i == 8 ? 11 : 6;
            quad(i >= 6 ? White : Amber, xy(x, 14), xy(x + 6, 8), xy(x + 5 + w, 8), xy(x + w - 1, 14));
        }
    }
    bool render() {
        pic.count = 0;
        pic.failed = false;
        if (f.rpm == Missing || !valid(f.settings)) return false;
        int layout = f.settings.layout;
        switch (layout) {
        case Classic:
            lamps();
            break;
        case GMeter:
            if (rpm) rect(lit, 67, 31, 1 + (43 * rpm + maximum / 2) / maximum, 4);
            acceleration();
            break;
        case Output:
        case Warmup: {
            int edge = (107 * rpm + maximum / 2) / maximum;
            if (edge) {
                rect(lit, 6, 12, edge + 1, 4);
                rect(White, 6, 16, edge + 1, 2);
            }
            if (layout == Output) {
                int power = f.torque * f.rpm;
                numeric(f.torque, 23, 33);
                numeric(f.torque == Missing ? Missing : (power + (power < 0 ? -4775 : 4775)) / 9550, 96,
                        33);
            } else {
                numeric(f.oil, 18, 33);
                numeric(f.engine, 91, 33);
            }
            break;
        }
        case Shift:
            bankFill(-1, false);
            bankFill(1, false);
            bankFill(-1, true);
            bankFill(1, true);
            break;
        case MView:
            railFill();
            break;
        default:
            return false;
        }
        // A shift must not reload the bitmap. Swap gear and readings together.
        if (layout == MView)
            digit(mostGearLetter(f.gear), 22, 46, 23, 15, White);
        else if (layout == GMeter)
            gear(75, 38);
        else
            gear(60, layout == Classic ? 36 : layout == Shift ? 28 : 24);
        if (layout != Classic && layout != MView)
            rpmDigits(layout == GMeter ? 100 : 48, layout == GMeter ? 41 : 54);
        return !pic.failed;
    }
};
} // namespace wb
} // namespace sport
