// Values shared by the Manager controller and the HUD renderer.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace sport {
// A transport selects a protocol. The menu selects a body and cluster.
enum Body { AnyBody, F30, F10 };
struct DisplayOptions {
    Body wbBody;
    bool waBitmap, waNative;
};
enum Transport { Video, F30Wa, WbNbt, WbClassic, Auto, F11Wa };
inline const char* transportName(Transport output) {
    switch (output) {
    case Video:
        return "video";
    case F30Wa:
        return "F30-6WA";
    case F11Wa:
        return "F10-6WA";
    case WbNbt:
        return "6WB-NBT";
    case WbClassic:
        return "6WB-Classic";
    default:
        return "auto";
    }
}
enum Signal {
    Rpm,
    Gear,
    Guidance,
    Parking,
    Temperature,
    Torque,
    Acceleration,
    Speed,
    Context,
    SignalCount
};
static const char* const property[] = {
    "engine.RPMSpeed",      "driving.gear",        "navigation.guidanceStatus",
    "sensors.PDCStatus",    "engine.temperature",  "engine.torque",
    "driving.acceleration", "driving.speedActual", "hmi.graphicalContext"};
enum Layout { Classic, Sprint, GMeter, Output, Warmup, Shift, Afterburner, MView, LayoutCount };
static const char* const layoutNames[] = {"Classic", "Sprint", "G-Meter",     "Output",
                                          "Warm-up", "Shift",  "Afterburner", "M View"};
enum { Missing = -32768 };

struct Scale {
    int maximum, red;
};
inline bool valid(Scale s) {
    return s.maximum >= 3000 && s.maximum <= 12000 && s.red >= 1500 && s.red <= s.maximum;
}
struct Settings {
    Scale scale;
    int layout, color, brightness, resume;
    bool palette;
};
inline Settings diesel() {
    Settings s = {{6000, 5000}, Classic, 0, 100, 1, false};
    return s;
}
inline bool valid(const Settings& s) {
    return valid(s.scale) && s.layout >= Classic && s.layout < LayoutCount && s.color >= 0 && s.color < 3 &&
           (s.brightness == 60 || s.brightness == 80 || s.brightness == 100) &&
           (s.resume == 0 || s.resume == 1);
}
struct Frame {
    int rpm, gear;
    Settings settings;
    int engine, oil, torque, lateral, longitudinal;
};
inline Frame emptyFrame(const Settings& s) {
    Frame f = {Missing, Missing, s, Missing, Missing, Missing, Missing, Missing};
    return f;
}
inline bool same(const Frame& a, const Frame& b) {
    return a.settings.palette == b.settings.palette && a.rpm == b.rpm && a.gear == b.gear &&
           a.settings.scale.maximum == b.settings.scale.maximum &&
           a.settings.scale.red == b.settings.scale.red && a.settings.layout == b.settings.layout &&
           a.settings.color == b.settings.color && a.settings.brightness == b.settings.brightness &&
           a.engine == b.engine && a.oil == b.oil && a.torque == b.torque && a.lateral == b.lateral &&
           a.longitudinal == b.longitudinal;
}
inline char gearLetter(int code) {
    // On this G30 the original decoder showed 5 in fourth (CDS code 8).
    if (code >= 5 && code <= 12) return char('1' + code - 5);
    return code == 1 ? 'N' : code == 2 ? 'R' : code == 3 ? 'P' : '-';
}

// CDS codes 4..14 denote the forward range. Only 5..12 have a
// numbered mapping in Sport HUD. Keep video decoding unchanged.
inline bool forwardGear(int code) {
    return code >= 4 && code <= 14;
}
inline char mostGearLetter(int code) {
    char ch = gearLetter(code);
    return ch == '-' && forwardGear(code) ? 'D' : ch;
}
inline bool mostGearAllowed(int code, bool selfTest) {
    return code == 3 || (!selfTest && (code == 1 || forwardGear(code)));
}

inline int outputTorque(int torque, int speed, int gear) {
    if (torque == Missing || torque >= 0) return torque;
    return speed == 0 || (speed == Missing && gearLetter(gear) == 'P') ? 0 : torque;
}

// Radial gain is highest near zero. Limit the dot to 1.5 g without
// changing the numeric reading or the direction of a diagonal vector.
inline int meterOffset(int component, int magnitude) {
    const int full = 1471; // 1.5 g, in hundredths of m/s²
    int divisor = magnitude < full ? full + magnitude : 2 * magnitude;
    return 216 * component / divisor;
}

inline bool space(unsigned short c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}
inline void spaces(const unsigned short*& p) {
    while (space(*p)) ++p;
}
inline bool take(const unsigned short*& p, char c) {
    spaces(p);
    if (*p != c) return false;
    ++p;
    return true;
}
inline bool key(const unsigned short*& p, const char* name) {
    if (!take(p, '"')) return false;
    while (*name)
        if (*p++ != *name++) return false;
    return *p++ == '"' && take(p, ':');
}
inline bool integer(const unsigned short*& p, int& value) {
    spaces(p);
    bool negative = *p == '-';
    if (negative) ++p;
    if (*p < '0' || *p > '9') return false;
    int n = 0;
    while (*p >= '0' && *p <= '9') {
        n = n * 10 + (*p++ - '0');
        if (n > 65535) return false;
    }
    value = negative ? -n : n;
    return true;
}
// CDS acceleration arrives as decimal m/s². Keep hundredths through the
// channel so small negative values and the 65535.00 sentinel stay distinct.
inline bool acceleration(const unsigned short*& p, int& value) {
    spaces(p);
    bool negative = *p == '-';
    int whole;
    if (!integer(p, whole)) return false;
    int fraction = 0;
    if (*p == '.') {
        ++p;
        if (*p < '0' || *p > '9') return false;
        fraction = (*p++ - '0') * 10;
        if (*p >= '0' && *p <= '9') fraction += *p++ - '0';
        while (*p >= '0' && *p <= '9') ++p;
    }
    value = whole * 100 + (negative ? -fraction : fraction);
    if (value < -6500 || value > 6500) value = Missing;
    return true;
}
struct Reading {
    int value, second;
};
inline int bounded(int v, int lo, int hi) {
    return v >= lo && v <= hi ? v : Missing;
}
// Only retain the camera veto. No widget or menu text enters the logs.
// A partial record or an unfamiliar shape cannot clear a previous veto.
inline Reading cameraView(const unsigned short* p) {
    const Reading none = {Missing, Missing};
    int context = Missing;
    bool camera = false;
    if (!take(p, '{')) return none;
    do {
        const unsigned short* field = p;
        int number;
        if (key(field, "visibleContext")) {
            if (context != Missing || !integer(field, context) || context < 0 || context == 65535)
                return none;
            p = field;
        } else {
            if (!take(p, '"')) return none;
            while (*p && *p != '"' && *p != '\\') ++p;
            if (!take(p, '"') || !take(p, ':')) return none;
            if (take(p, '"')) {
                while (*p && *p != '"' && *p != '\\') {
                    const char* word = "camera";
                    const unsigned short* text = p++;
                    while (*word && (*text | 32) == *word) {
                        ++word;
                        ++text;
                    }
                    if (!*word) camera = true;
                }
                if (!take(p, '"')) return none;
            } else if (!integer(p, number))
                return none;
        }
    } while (take(p, ','));
    if (!take(p, '}') || !take(p, '}') || context == Missing) return none;
    spaces(p);
    if (*p) return none;
    Reading result = {int(camera || context == 1023 || context == 692), Missing};
    return result;
}
inline Reading reading(Signal signal, const unsigned short* p, bool mostGears = false) {
    const Reading none = {Missing, Missing};
    if (!p || unsigned(signal) >= SignalCount) return none;
    const char* field = strchr(property[signal], '.') + 1;
    int value, second = Missing;
    spaces(p);
    if (signal == Guidance && *p >= '0' && *p <= '9') {
        if (!integer(p, value)) return none;
        spaces(p);
        if (*p) return none;
        Reading scalar = {bounded(value, 0, 15), Missing};
        return scalar;
    }
    if (!take(p, '{') || !key(p, field)) return none;
    if (signal == Context) return cameraView(p);
    // Parse the two known nested CDS shapes in either field order.
    if (signal == Temperature || signal == Acceleration) {
        const char* firstName = signal == Temperature ? "engine" : "lateral";
        const char* secondName = signal == Temperature ? "oil" : "longitudinal";
        if (!take(p, '{')) return none;
        const unsigned short* start = p;
        bool swapped = !key(p, firstName);
        if (swapped) {
            p = start;
            if (!key(p, secondName)) return none;
        }
        bool (*parse)(const unsigned short*&, int&) = signal == Temperature ? integer : acceleration;
        if (!parse(p, swapped ? second : value)) return none;
        if (take(p, ',')) {
            if (!key(p, swapped ? firstName : secondName) || !parse(p, swapped ? value : second))
                return none;
        } else if (swapped)
            value = Missing;
        if (!take(p, '}')) return none;
    } else if (!integer(p, value))
        return none;
    if (!take(p, '}')) return none;
    spaces(p);
    if (*p) return none;
    Reading r = {value, Missing};
    switch (signal) {
    case Rpm:
        r.value = bounded(value, 0, 16000);
        break;
    case Gear:
        if ((mostGears ? mostGearLetter(value) : gearLetter(value)) == '-') return none;
        break;
    case Temperature:
        r.value = bounded(value, -50, 200);
        r.second = bounded(second, -50, 200);
        break;
    case Acceleration:
        r.second = second;
        break;
    case Torque:
        r.value = bounded(value, -2000, 2000);
        break;
    case Speed:
        r.value = bounded(value, 0, 500);
        break;
    case Guidance:
    case Parking:
        r.value = bounded(value, 0, 15);
        break;
    default:
        return none;
    }
    return r;
}
} // namespace sport
