#pragma once
#include "diagnostics.hpp"
#include "telemetry.hpp"
#include <stdio.h>

namespace sport {
// Values are also written into the shared channel and diagnostic logs.
enum Intervention {
    Clear = 0,
    Factory = 1,
    ParkingView = 2,
    OtherApp = 3,
    AndroidMap = 4,
    CarPlay = 5,
    Uncertain = 6,
    DataGap = 7
};

inline const char* reasonText(Intervention why) {
    switch (why) {
    case Clear:
        return "Clear";
    case Factory:
        return "BMW guidance";
    case ParkingView:
        return "Parking view";
    case AndroidMap:
        return "Android Auto map";
    case CarPlay:
        return "CarPlay guidance";
    case Uncertain:
        return "HUD owner unknown";
    case DataGap:
        return "Waiting for car data";
    default:
        return "HUD busy";
    }
}

// A different client can reuse our Guidance handle. Never blank or send
// cancellation to a successor, even if a normal stop was already in flight.
inline bool relinquishOnly(unsigned reason) {
    return reason == Factory || reason == OtherApp || reason == CarPlay || reason == Uncertain;
}

inline bool handoffExit(int rc) {
    return rc == 0 || rc == 130 || rc == StaleChannel || rc == Cancelled || rc == LinkFailed;
}

inline bool transient(int rc) {
    // All retries start from preflight. A cluster selection can become a HUD
    // selection during boot. Unsupported geometry and address conflicts cannot.
    return rc == LinkFailed || rc == SelectHud || rc == Busy || rc == StaleChannel || rc == ScreenFailed ||
           rc == GuidanceFailed || rc == PostFailed || rc == 91 || rc == 94 || rc == 97 || rc == 98;
}

struct Session {
    bool requested, automatic;
    bool route, pdc, reverse;
    Intervention blocked;
    unsigned retries;
    uint32_t readyAt;
    bool parkedOff, running, waitForStart;
    uint32_t firstRunning;
    bool confirming;

    void start(uint32_t now, bool resume) {
        *this = Session();
        requested = true;
        automatic = resume;
        // Allow the initial CDS snapshots to arrive before claiming the HUD.
        readyAt = now + 800;
    }
    void observe(Signal signal, int value) {
        if (value == Missing) return;
        if (signal == Guidance) route = value != 0;
        if (signal == Parking) pdc = value == 1;
        if (signal == Gear) reverse = value == 2;
    }
    Intervention priority(Intervention external) const {
        if (route) return Factory;
        if (relinquishOnly(external)) return external;
        if (reverse || pdc) return ParkingView;
        return external;
    }
    void update(Intervention reason, uint32_t now) {
        if (!automatic && (reason != Clear || waitForStart || (retries && !ready(now)))) requested = false;
        if (reason == blocked) return;
        blocked = reason;
        if (reason == Clear && int32_t(readyAt - now) < 1800) readyAt = now + 1800;
    }
    bool ready(uint32_t now) const {
        return requested && !waitForStart && blocked == Clear && int32_t(now - readyAt) >= 0;
    }
    // One observed parked engine start per manual session. Never tear down
    // an active display based on RPM, or treat RPM as evidence of ownership.
    void engine(int rpm, int gear, uint32_t now) {
        if (running || !automatic || !requested) return;
        if (rpm == 0 && gear == 3) parkedOff = true;
        if (rpm < 450) {
            confirming = false;
            return;
        }
        if (!confirming) {
            firstRunning = now;
            confirming = true;
        }
        if (now - firstRunning < 1000) return;
        running = true;
        if (!parkedOff) return;
        printf("HUD_RECOVERY t=%u engine=start blocked=%u retries=%u waiting=%d\n", now, unsigned(blocked),
               retries, int(waitForStart));
        if (waitForStart || retries) {
            retries = 0;
            waitForStart = false;
            readyAt = now + 1800;
        }
    }
    bool retry(int rc, uint32_t now) {
        // Called only after reaping the previous supervisor. A cleanup error
        // takes precedence over the original error in both child processes.
        if (requested && automatic && transient(rc)) {
            if (retries < 5) {
                unsigned delay = retries == 4 ? 30000u : 2000u << retries;
                ++retries;
                readyAt = now + delay;
                printf("HUD_RECOVERY t=%u code=%d retry=%u delay_ms=%u\n", now, rc, retries, delay);
                return true;
            }
            // The car may keep offering the cluster long after guidance ends.
            // Recheck the destination at the existing cap without resetting the fault budget.
            if (rc == SelectHud) {
                readyAt = now + 30000;
                printf("HUD_RECOVERY t=%u code=%d wait=hud delay_ms=30000\n", now, rc);
                return true;
            }
            if (parkedOff && !running) {
                waitForStart = true;
                printf("HUD_RECOVERY t=%u code=%d wait=engine\n", now, rc);
                return true;
            }
        }
        requested = false;
        return false;
    }
};
} // namespace sport
