#pragma once
#include "channel.hpp"
#include "layouts.hpp"
#include "session.hpp"
#include <stdlib.h>
#include <errno.h>

namespace manager {
using namespace sport;

// Manager replaces values in place. Reject a partial line or the tail of
// an older, longer write. No persistent descriptors across app updates.
inline int readFile(const char* path, char* buf, size_t capacity) {
    int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags);
    if (fd < 0) return errno == ENOENT ? -2 : -1;
    ssize_t n = read(fd, buf, capacity);
    close(fd);
    if (n <= 0 || size_t(n) >= capacity || memchr(buf, 0, n)) return -1;
    buf[n] = 0;
    return int(n);
}

enum Option {
#define OPTION(key, label, initial, choices) key,
#include "settings.inc"
#undef OPTION
    Count
};
struct OptionSpec {
    const char *key, *choices;
};
static const OptionSpec schema[] = {
#define OPTION(key, label, initial, choices) {#key, choices},
#include "settings.inc"
#undef OPTION
};

inline int choice(const char* list, const char* text) {
    for (int i = 0;; ++i) {
        const char* end = strchr(list, ',');
        size_t n = end ? size_t(end - list) : strlen(list);
        if (strlen(text) == n && !memcmp(list, text, n)) return i;
        if (!end) return -1;
        list = end + 1;
    }
}

inline bool readSettings(const char* path, Settings& out, bool upgradeCheck = false, bool* selfTest = 0,
                         Transport* selected = 0, bool* observe = 0, DisplayOptions* options = 0,
                         bool* clear = 0) {
    char buf[512];
    if (readFile(path, buf, sizeof(buf)) < 11 || strncmp(buf, "NBTVALUES1\n", 11)) return false;
    unsigned seen = 0;
    bool oldGauges = false;
    int index[Count] = {};
    const char* value[Count] = {};
    for (char* p = buf + 11; *p;) {
        char* end = strchr(p, '\n');
        if (!end) return false;
        *end = 0;
        char* eq = strchr(p, '=');
        if (!eq) return false;
        *eq++ = 0;
        // Manager probes the new executable with the installed version's
        // settings before publishing the new schema. Only the probe can
        // receive the two-selector snapshot from 1.0.0.
        if (upgradeCheck && !strcmp(p, "gauges")) {
            if (oldGauges || choice("g-meter,output,warm-up", eq) < 0) return false;
            oldGauges = true;
            p = end + 1;
            continue;
        }
        int i = 0;
        while (i < Count && strcmp(schema[i].key, p)) ++i;
        if (i == Count || (seen & (1u << i))) return false;
        index[i] = choice(schema[i].choices, eq);
        // The install probe receives the previous package's snapshot. A
        // retired name is never a valid choice for a new display session.
        if (upgradeCheck && i == transport && index[i] < 0 &&
            choice("video,6wb-nbt,6wb-classic,6wa-f11", eq) >= 0)
            index[i] = 0;
        // Sequences 21 and 22 used "bitmap". Manager drops retired choices
        // on migration, so the upgrade probe selects the new vector default.
        if (upgradeCheck && i == wa_render && !strcmp(eq, "bitmap")) index[i] = 0;
        if (index[i] < 0 && i != layout) return false;
        value[i] = eq;
        seen |= 1u << i;
        p = end + 1;
    }
    // Early releases predate Start mode. Accept these snapshots
    // only during a Manager upgrade probe, never for a normal launch.
    if (upgradeCheck && !value[mode])
        seen |= 1u << mode;
    else if (oldGauges)
        return false;
    // A package check sees the previous settings before Manager merges
    // the new default. Never guess a transport for a partial live record.
    if (upgradeCheck && !value[transport]) seen |= 1u << transport;
    // Through 1.1.7 the calibration option was absent. Its default is off.
    if (upgradeCheck && !value[palette]) seen |= 1u << palette;
    if (upgradeCheck && !value[wa_fit]) {
        if (!value[wb_layout] && !value[wa_render]) seen |= (1u << wb_layout) | (1u << wa_render);
        if (value[wa_render] && !strcmp(value[wa_render], "hybrid")) return false;
        seen |= 1u << wa_fit;
    } else if (value[wa_render] && !strcmp(value[wa_render], "bitmap")) {
        return false;
    }
    if (seen != (1u << Count) - 1) return false;
    if (oldGauges) {
        if (choice("classic,sprint,shift,afterburner,m-view,gauges", value[layout]) < 0) return false;
        // Matches Manager's fallback for a value absent from the new choices.
        if (index[layout] < 0) index[layout] = 0;
    }
    if (index[layout] < 0 || index[layout] >= MenuCount) return false;
    Settings s = {{atoi(value[maximum]), atoi(value[red])},
                  menuLayouts[index[layout]],
                  index[accent],
                  atoi(value[brightness]),
                  index[resume],
                  index[palette] == 1};
    if (s.scale.red > s.scale.maximum) s.scale.red = s.scale.maximum;
    if (!valid(s)) return false;
    out = s;
    const char* profile = value[transport] ? value[transport] : "auto";
    Transport output = Auto;
    DisplayOptions display = {};
    if (upgradeCheck && !value[wa_render] && !strcmp(profile, "6wb-classic"))
        output = WbClassic;
    else if (upgradeCheck && !value[wa_render] && !strcmp(profile, "6wb-nbt"))
        output = WbNbt;
    else if (upgradeCheck && !value[wa_render] && !strcmp(profile, "6wa-f11"))
        output = F11Wa;
    else if (!strcmp(profile, "g30-video") || (upgradeCheck && !strcmp(profile, "video")))
        output = Video;
    else if (!strcmp(profile, "f30-6wa")) {
        output = F30Wa;
        display.waBitmap = index[wa_render] == 1;
        display.waNative = index[wa_fit] == 1;
    } else if (!strcmp(profile, "f10-6wa"))
        output = F11Wa;
    else if (!strcmp(profile, "f30-6wb") || !strcmp(profile, "f10-6wb")) {
        output = index[wb_layout] == 1 ? WbClassic : WbNbt;
        display.wbBody = !strcmp(profile, "f30-6wb") ? F30 : F10;
    }
    if (selected) *selected = output;
    if (options) *options = display;
    if (selfTest) *selfTest = index[mode] == 1;
    if (observe) *observe = index[mode] == 2;
    if (clear) *clear = index[mode] == 3;
    return true;
}

// A CDS value is one decimal sequence number, a space, and the original
// printable JSON. The telemetry parser also handles BMW's missing-value sentinels.
inline bool decode(Signal id, const char* line, int n, uint64_t& serial, Reading& result,
                   bool mostGears = false) {
    if (n < 4 || n > 222 || line[n - 1] != '\n') return false;
    int i = 0;
    uint64_t seq = 0;
    while (i < n && line[i] >= '0' && line[i] <= '9') {
        unsigned digit = line[i++] - '0';
        if (seq > (~uint64_t(0) - digit) / 10) return false;
        seq = seq * 10 + digit;
    }
    if (!i || (i > 1 && *line == '0') || line[i++] != ' ' || n - 1 - i > 200) return false;
    unsigned short text[201];
    int count = 0;
    while (i < n - 1) {
        if (line[i] < 32 || line[i] > 126) return false;
        text[count++] = line[i++];
    }
    text[count] = 0;
    result = reading(id, text, mostGears);
    serial = seq;
    return true;
}

struct Sample {
    uint64_t serial;
    uint32_t changed;
    Reading data;
    bool seen, unreadable, absent;
    Reading get(uint32_t t, bool eventOnly = false) const {
        const Reading none = {Missing, Missing};
        return seen && !unreadable && (eventOnly || t - changed <= 3000) ? data : none;
    }
};

// Engine and oil arrive in the same CDS record, but either field can be
// absent or unavailable. Only a valid reading renews that field's timer.
struct TemperatureValue {
    enum { HoldMs = 30000 };
    uint32_t received;
    int degrees;
    bool seen;

    void update(int value, uint32_t t) {
        if (value == Missing) return;
        degrees = value;
        received = t;
        seen = true;
    }
    int get(uint32_t t) const { return seen && t - received <= HoldMs ? degrees : Missing; }
};

struct Telemetry {
    Sample samples[SignalCount];
    TemperatureValue engine, oil;
    bool camera, mostGears;

    void prime(const char* dir, uint32_t t) {
        // A shared file can outlive a session. Remember its sequence without
        // treating a reading left by a previous launch as a fresh sample.
        update(dir, Gear, t - 3001);
        update(dir, Parking, t - 3001);
        update(dir, Temperature, t - TemperatureValue::HoldMs - 1);
    }

    void update(const char* dir, Signal id, uint32_t t) {
        char path[320], line[223];
        int len = snprintf(path, sizeof(path), "%s/nbt-bridge1-cds-%s", dir, property[id]);
        if (len <= 0 || len >= int(sizeof(path))) return;
        Sample& s = samples[id];
        uint64_t seq;
        Reading data;
        // A writer may have replaced only part of the record. Retry once
        // without extending the lifetime of a previously seen sequence.
        for (int attempt = 0;; ++attempt) {
            int n = readFile(path, line, sizeof(line));
            if (decode(id, line, n, seq, data, mostGears)) break;
            if (!attempt && n != -2) continue;
            s.absent = n == -2;
            s.unreadable = id == Gear || id == Speed || id == Parking || id == Guidance || id == Rpm;
            return;
        }
        s.unreadable = s.absent = false;
        if (id == Context && data.value != Missing) camera = data.value == 1;
        const bool sameRecord = s.seen && s.serial == seq;
        if (sameRecord && s.data.value == data.value && s.data.second == data.second) return;
        if (id == Temperature) {
            if (!sameRecord || s.data.value != data.value) engine.update(data.value, t);
            if (!sameRecord || s.data.second != data.second) oil.update(data.second, t);
        }
        s.seen = true;
        s.serial = seq;
        s.changed = t;
        s.data = data;
    }

    Frame snapshot(uint32_t t, const Settings& settings) const {
        Frame f = emptyFrame(settings);
        f.rpm = samples[Rpm].get(t).value;
        f.gear = samples[Gear].get(t).value;
        f.engine = engine.get(t);
        f.oil = oil.get(t);
        const int speed = samples[Speed].get(t).value;
        f.torque = outputTorque(samples[Torque].get(t).value, speed, f.gear);
        f.settings.palette = settings.palette && mostGears && f.gear == 3 && speed == 0;
        Reading g = samples[Acceleration].get(t);
        f.lateral = g.value;
        f.longitudinal = g.second;
        return f;
    }

    bool observe(Session& session, uint32_t t) const {
        int route = samples[Guidance].get(t, true).value;
        int pdc = samples[Parking].get(t).value;
        int gear = samples[Gear].get(t).value;
        session.observe(Guidance, route);
        session.observe(Parking, pdc);
        session.observe(Gear, gear);
        return route != Missing && pdc != Missing && gear != Missing;
    }
};
} // namespace manager
