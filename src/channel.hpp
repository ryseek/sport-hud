#pragma once
#include "telemetry.hpp"
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

namespace sport {
inline uint32_t now() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return uint32_t(t.tv_sec) * 1000 + t.tv_nsec / 1000000;
}
inline int createChannel(char (&name)[64]) {
    static unsigned serial;
    for (int attempt = 0; attempt < 8; ++attempt) {
        snprintf(name, sizeof(name), "/sport-hud-%lu-%u-%u", (unsigned long)getpid(), now(), ++serial);
        int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd >= 0) return fd;
        if (errno != EEXIST) break;
    }
    name[0] = 0;
    return -1;
}
inline bool channelName(const char* name) {
    const char prefix[] = "/sport-hud-";
    if (!name || strncmp(name, prefix, sizeof(prefix) - 1)) return false;
    const char* p = name + sizeof(prefix) - 1;
    for (unsigned i = 0; i < 3; ++i) {
        const char* start = p;
        while (*p >= '0' && *p <= '9') ++p;
        if (p == start || (i < 2 && *p++ != '-')) return false;
    }
    return !*p;
}
inline void barrier() {
#if defined(__arm__)
    __asm__ __volatile__("dmb" ::: "memory");
#else
    __sync_synchronize();
#endif
}
// POSIX shared memory, mode 0600, unique to this launch. All
// frame words are aligned. The renderer owns the three status bytes.
struct Channel {
    volatile uint32_t sequence;
    // Keep the first-frame timeout independent of later layout changes.
    // An empty mostShown means the display is between complete drawings.
    enum { HybridUnknown = 1, HybridDisplayed = 2 };
    volatile uint8_t posted, mostShown, hybridPosted;
    // The controller requests cooperative release before Manager Stop.
    volatile uint8_t liveClear;
    volatile uint32_t published;
    static uint8_t presentation(const Frame& f, bool chart) {
        return uint8_t(1 + (chart ? int(LayoutCount) : f.settings.layout));
    }
    volatile uint32_t stopRequested;
    // Set once, before spawning the supervisor. Completion is reported
    // separately so an interrupted check can never pass as a clean test.
    volatile uint32_t selfTest, linkVerified;
    // Only the supervisor writes this word, after cleanup. HMI ignores
    // SIGCHLD on this firmware, so waitpid may never deliver its exit code.
    volatile unsigned resultPlusOne;
    volatile uint32_t intervention;
    volatile int rpm, gear, maximum, red, layout, color, brightness, engine, oil, torque, lateral,
        longitudinal;
    // Published before the renderer sends its first Guidance request.
    volatile uint32_t guidancePort;
    // A manually selected F30 can use a fixed profile after two silent
    // buffers. In that case mostProfile is set but linkVerified stays zero.
    volatile uint32_t mostProfile;
    // A temporary CDS interruption keeps the same MOST subscription alive.
    volatile uint32_t mostPause;
    // Renderer holds all writes until the windshield route is verified again.
    volatile uint32_t routeWait;
    // Controller has confirmed a live calibration request, Park and zero speed.
    volatile uint32_t palette;
    // Set before spawn. Changing profiles requires a fresh display session.
    DisplayOptions display;
    void publish(const Frame& f, uint32_t t) {
        ++sequence;
        barrier();
        rpm = f.rpm;
        gear = f.gear;
        maximum = f.settings.scale.maximum;
        red = f.settings.scale.red;
        layout = f.settings.layout;
        color = f.settings.color;
        brightness = f.settings.brightness;
        engine = f.engine;
        oil = f.oil;
        torque = f.torque;
        lateral = f.lateral;
        longitudinal = f.longitudinal;
        palette = f.settings.palette;
        published = t;
        barrier();
        ++sequence;
    }
    bool read(Frame& out, uint32_t t) const {
        uint32_t before = sequence;
        if (!before || (before & 1)) return false;
        barrier();
        Frame f = {rpm,     gear,        {{maximum, red}, layout, color, brightness, 0, palette == 1},
                   engine,  oil,         torque,
                   lateral, longitudinal};
        uint32_t stamp = published;
        barrier();
        if (sequence != before || !valid(f.settings) || t - stamp > 3000) return false;
        out = f;
        return true;
    }
};
inline Channel* mapChannel(int fd) {
    struct stat st;
    if (fd < 0 || fstat(fd, &st)) return 0;
#ifdef __APPLE__
    // Darwin rounds the length of a POSIX shared memory object to pages.
    // Keep the exact structure size check on the QNX target.
    if (st.st_size != getpagesize() && st.st_size != sizeof(Channel)) return 0;
#else
    if (st.st_size != sizeof(Channel)) return 0;
#endif
    void* p = mmap(0, sizeof(Channel), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    return p == MAP_FAILED ? 0 : static_cast<Channel*>(p);
}
} // namespace sport
