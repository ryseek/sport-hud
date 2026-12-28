#pragma once
#include "bridge.hpp"

namespace sport {
// A MOST subscription has a one-shot registry. Keep it during a short gap
// in the car data, but never start a second renderer on the same socket.
struct MostSession {
    enum Cause {
        Ready,
        Navigation,
        Producer,
        Camera,
        ParkingActive,
        OutOfPark,
        Moving,
        UnknownOwner,
        NoGuidance,
        NoGear,
        NoSpeed,
        NoParking,
        InvalidParking = 13, // Keep diagnostic IDs stable after retiring cause 12.
        NoRpm,
        Reverse,
        SpeedConflict
    };
    enum Decision { Wait, Proceed, End };
    enum { Warmup = 2200, Startup = 15000, Grace = 5000, Stable = 500 };
    Cause cause;
    uint32_t clearSince, gapSince;
    bool clearing, holding, parking;

    static const char* label(Cause c) {
        switch (c) {
        case Navigation:
            return "BMW guidance";
        case Producer:
            return "Other HUD user";
        case Camera:
            return "Camera active";
        case ParkingActive:
            return "Parking active";
        case OutOfPark:
            return "Select Park";
        case Moving:
            return "Vehicle moving";
        case Reverse:
            return "Reverse";
        case SpeedConflict:
            return "Check gear and speed";
        case UnknownOwner:
            return "HUD owner unknown";
        case NoGuidance:
            return "No guidance data";
        case NoGear:
            return "No gear data";
        case NoSpeed:
            return "No speed data";
        case NoParking:
            return "No parking data";
        case InvalidParking:
            return "Invalid PDC status";
        case NoRpm:
            return "No RPM data";
        default:
            return "Checking car data";
        }
    }
    static Cause assess(const manager::Telemetry& d, uint32_t t, Intervention external, bool test) {
        const manager::Sample* s = d.samples;
        int nav = s[Guidance].get(t, true).value, gear = s[Gear].get(t).value;
        int speed = s[Speed].get(t).value, pdc = s[Parking].get(t).value;
        // A confirmed intervention always wins over a simultaneous data gap.
        if (nav > 0) return Navigation;
        if (external != Clear && external != Uncertain) return Producer;
        if (d.camera) return Camera;
        // Stock Manager treats 1 as active. We observed 2 in Park and in
        // normal driving. Require the independent gear, speed and camera checks.
        if (pdc == 1) return ParkingActive;
        if (gear != Missing && !mostGearAllowed(gear, test)) {
            if (test) return OutOfPark;
            return gear == 2 ? Reverse : NoGear;
        }
        if (speed > 0 && test) return Moving;
        if (speed > 0 && (gear == 3 || gear == 1)) return SpeedConflict;
        if (external == Uncertain) return UnknownOwner;
        if (nav == Missing) return NoGuidance;
        if (gear == Missing) return NoGear;
        if (speed == Missing) return NoSpeed;
        if (pdc == Missing) return NoParking;
        if (pdc > 2) return InvalidParking;
        if (!test && s[Rpm].get(t).value == Missing) return NoRpm;
        return Ready;
    }
    static bool temporary(Cause c) {
        return c == NoSpeed || c == NoGear || c == NoParking || c == NoGuidance || c == NoRpm ||
               c == InvalidParking || c == UnknownOwner || c == SpeedConflict;
    }
    int failure() const {
        if (cause == OutOfPark || cause == Moving) return NotParked;
        return cause == Ready || temporary(cause) ? StaleChannel : Busy;
    }
    Decision check(Cause current, uint32_t t, uint32_t elapsed, bool live, bool resume,
                   bool selfTest = false) {
        cause = current;
        // A parking manoeuvre can outlast the data-gap timeout. Hide our
        // picture but keep the one-shot registry so D can resume on this link.
        if (live && resume && !selfTest &&
            (cause == Reverse || cause == ParkingActive || cause == Camera)) {
            clearing = false;
            parking = holding = true;
            return Wait;
        }
        if (parking) {
            parking = false;
            gapSince = t;
        }
        if (cause != Ready) {
            clearing = false;
            if (live) {
                if (!temporary(cause) || !resume) return End;
                if (!holding) gapSince = t;
                holding = true;
            }
        } else if (!clearing) {
            clearSince = t;
            clearing = true;
        }
        if (live && holding && (!resume || t - gapSince >= Grace)) return End;
        if (!live && elapsed >= Startup) return End;
        if (clearing && t - clearSince >= Stable && elapsed >= Warmup) {
            holding = false;
            return Proceed;
        }
        return Wait;
    }
    static void report(const manager::Telemetry& data, uint32_t t, Cause reason, const char* phase,
                       Intervention external) {
        const Signal keys[] = {Gear, Speed, Parking, Guidance, Rpm};
        printf("HUD_GATE phase=%s cause=%u camera=%d external=%u", phase, unsigned(reason),
               int(data.camera), unsigned(external));
        for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
            const manager::Sample& s = data.samples[keys[i]];
            const char* state = s.absent                                         ? "missing"
                                : s.unreadable                                   ? "unreadable"
                                : !s.seen                                        ? "missing"
                                : s.data.value == Missing                        ? "invalid"
                                : s.get(t, keys[i] == Guidance).value == Missing ? "stale"
                                                                                 : "ok";
            printf(" %s=%d/%s/%u", strchr(property[keys[i]], '.') + 1, s.seen ? s.data.value : Missing,
                   state, s.seen ? t - s.changed : 0);
        }
        printf(" reason=%s\n", label(reason));
    }
};
} // namespace sport
