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
        for (int i = 0; i < n; ++i) digit(digits[i], left + i * (width + 1), top, width, 12, band(rpm));
    }
    // On the 6WB buffers fill 9 is opaque black. Expose the correct
    // portion of the RGB artwork instead of tinting it with the icon palette.
    static Ink mask() { return Ink(9); }
    void lamps() {
        int litCount = 0;
        while (litCount < 8 && rpm >= (((2 * litCount + 1) * 255 + 8) / 16 * maximum + 127) / 255)
            ++litCount;
        if (litCount < 8) arc(litCount / 8., 1., 102, 110, mask(), 16);
        const double end = double(rpm) / maximum;
        const double caution = double(red - 500) / maximum;
        arc(0, end < caution ? end : caution, 95, 99, White, 15);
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
    void coverBank(int side) {
        if (rpm >= maximum) return;
        // The banks fill from the sides in. Leave the gear below the centre
        // clear even when the whole bank is covered.
        Point v[24];
        for (int i = 0; i < 12; ++i) {
            double x = (230. * (maximum - rpm) / maximum) * i / 11;
            double top = 43 + x * x / 860, bottom = top + 34 - x / 16 + 25;
            v[i] = rounded((261 + side * (i ? x + 3 : -4)) * 120. / 522, (top - 9) * 72. / 313);
            v[23 - i] = rounded((261 + side * (i ? x + 11 : -4)) * 120. / 522, (bottom + 5) * 72. / 313);
        }
        pic.add(mask(), v, 24);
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
        quad(mask(), xy(a.x - 2, a.y), xy(a.x + 2, a.y), xy(b.x + 2, b.y + 2), xy(b.x - 2, b.y + 2));
        quad(White, xy(a.x - 1, a.y), xy(a.x + 1, a.y), xy(b.x + 1, b.y + 1), xy(b.x - 1, b.y + 1));
        int count = 0;
        while (count < 9 && rpm >= (count >= 6 ? red : red - 500 + count * 500 / 6)) ++count;
        if (count < 9) {
            int x = 35 + int(7.6 * count + .5);
            quad(mask(), xy(x - 1, 15), xy(x + 6, 7), xy(116, 7), xy(116, 15));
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
            if (rpm < maximum) {
                int edge = 66 + (45 * rpm + maximum / 2) / maximum;
                rect(mask(), edge, 30, 114 - edge, 6);
            }
            acceleration();
            break;
        case Output:
        case Warmup: {
            int edge = 6 + (107 * rpm + maximum / 2) / maximum;
            if (rpm < maximum) rect(mask(), edge, 8, 117 - edge, 11);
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
            coverBank(-1);
            coverBank(1);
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
