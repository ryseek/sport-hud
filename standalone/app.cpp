#include "framework.hpp"
#include "channel.hpp"
#include "layouts.hpp"
#include "diagnostics.hpp"
#include "session.hpp"
#include "producers.hpp"
#include "recovery_log.hpp"
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <new>

namespace {
using namespace bmw;
const char helper[] = "/opt/hmi/ID5/data/ro/Plugins/SportHUD/sport-hud";
// The offline HMI mounts its writable data directory at an alternate path.
const char* prefs;
static const char stockPrefs[] = "/var/opt/hmi/data/rw/sport-hud.conf";
static const char simulationPrefs[] = "/fs/sda0/opt/hmi/data/rw/sport-hud.conf";
static PluginApp* app;
static void* table[36];
static sport::Settings settings;
static sport::Session session;
static sport::ProducerWatch producers;
static sport::RecoveryLog events;
static sport::Channel* channel;
static pid_t child = -1;
static char path[64];
static uintptr_t appGeneration;
static bool stopping, shown, scheduled, saved, releaseNotice;
static bool selfTest;
static uint32_t requestedAt;
static const char* cancelled;
static bool subscribed[sport::SignalCount];
static uint32_t launchedAt, lastCheck, stopTime;
static sport::Intervention external, yielded;
struct Sample {
    sport::Reading reading;
    uint32_t time, request;
    bool pending;
};
static Sample samples[sport::SignalCount];
static char currentStatus[80];

void label(unsigned id, const char* text) {
    app->updateModel(id, BasicString<char>(text));
}
void status(const char* message) {
    char text[80];
    snprintf(text, sizeof(text), "%s  /  %s", sport::layoutNames[settings.layout], message);
    if (strcmp(currentStatus, text)) {
        strcpy(currentStatus, text);
        label(30, text);
    }
}
void describeSettings() {
    static const char* colors[] = {"M Power", "White", "Amber"};
    char text[100];
    snprintf(text, sizeof(text), "Max %d  /  Red %d RPM%s", settings.scale.maximum, settings.scale.red,
             saved ? "" : " (unsaved)");
    label(34, text);
    snprintf(text, sizeof(text), "%s%s", sport::layoutNames[settings.layout], saved ? "" : " (unsaved)");
    label(50, text);
    const char* palette = settings.layout == sport::MView ? "M View" : colors[settings.color];
    snprintf(text, sizeof(text), "%s  /  %d%%  /  %s%s", palette, settings.brightness,
             settings.resume ? "Auto resume" : "Manual restart", saved ? "" : " (unsaved)");
    label(51, text);
}
void saveSettings() {
    char pending[96];
    snprintf(pending, sizeof(pending), "%s.new", prefs);
    FILE* f = fopen(pending, "w");
    saved = false;
    if (f) {
        bool written = fprintf(f, "%d %d %d %d %d %d\n", settings.scale.maximum, settings.scale.red,
                               settings.layout, settings.color, settings.brightness, settings.resume) > 0;
        saved = fclose(f) == 0 && written && rename(pending, prefs) == 0;
    }
    describeSettings();
    printf("[SportHUD] scale=%d red=%d releasing=%d layout=%d color=%d brightness=%d resume=%d saved=%d\n",
           settings.scale.maximum, settings.scale.red, int(stopping && child > 0), settings.layout,
           settings.color, settings.brightness, settings.resume, int(saved));
    fflush(stdout);
}
bool adjust(void* object, const Parcel&) {
    int id = int(reinterpret_cast<uintptr_t>(object));
    sport::Settings next = settings;
    if (sport::selectable(id - 60))
        next.layout = id - 60;
    else
        switch (id) {
        case 23:
            next.scale.maximum -= 500;
            break;
        case 24:
            next.scale.maximum += 500;
            break;
        case 25:
            next.scale.red -= 250;
            break;
        case 26:
            next.scale.red += 250;
            break;
        case 27:
            if (settings.layout == sport::MView) {
                label(51, "Fixed palette. Change brightness below.");
                return true;
            }
            next.color = (next.color + 1) % 3;
            break;
        case 28:
            next.brightness = next.brightness == 60 ? 100 : next.brightness - 20;
            break;
        case 29:
            next.resume = !next.resume;
            break;
        case 68:
            next = sport::diesel();
            break;
        default:
            return false;
        }
    if (next.scale.red > next.scale.maximum && id == 23) next.scale.red = next.scale.maximum;
    if (!sport::valid(next)) return true;
    settings = next;
    session.automatic = settings.resume && !selfTest;
    if (!session.automatic && session.blocked != sport::Clear) session.requested = false;
    saveSettings();
    if (!session.requested && child <= 0)
        status("Ready");
    else if (shown && !stopping)
        status("HUD active");
    return true;
}

bool receive(void* context, const BasicString<unsigned short>& text) {
    uintptr_t token = reinterpret_cast<uintptr_t>(context);
    unsigned index = token & 7;
    if (!app || (token >> 3) != appGeneration || index >= sport::SignalCount ||
        (!session.requested && child <= 0))
        return true;
    Sample& s = samples[index];
    s.pending = false;
    sport::Signal signal = sport::Signal(index);
    s.reading = sport::reading(signal, text.raw());
    s.time = sport::now();
    session.observe(signal, s.reading.value);
    if (signal == sport::Rpm && channel && session.requested && !stopping && !session.route)
        channel->publishRpm(s.reading.value);
    // Notify the worker immediately, even when a simultaneous Stop is pending.
    if (channel && session.route && channel->intervention != sport::Factory) {
        // The worker can exit between this callback and the next tick.
        // Record the handoff before publishing it so reap can resume later.
        yielded = sport::Factory;
        session.update(yielded, s.time);
        channel->intervention = sport::Factory;
    }
    return true;
}
bool needed(unsigned i) {
    return i <= sport::Parking || (i == sport::Temperature && settings.layout == sport::Warmup) ||
           ((i == sport::Torque || i == sport::Speed) && settings.layout == sport::Output) ||
           (i == sport::Acceleration && settings.layout == sport::GMeter);
}
sport::Frame snapshot(uint32_t now) {
    sport::Frame f = sport::emptyFrame(settings);
    int speed = sport::Missing;
    for (unsigned i = 0; i < sport::SignalCount; ++i) {
        if (!needed(i)) continue;
        Sample& s = samples[i];
        // ID5_2111 stores one callback per property. A get replaces the
        // subscription's delegate, and later events go to that same slot.
        // Use the same persistent delegate for both. Pending only limits retries.
        Cds listener = {reinterpret_cast<void*>((appGeneration << 3) | i), receive};
        if (!subscribed[i]) {
            BasicString<char> name(sport::property[i]);
            subscribed[i] = true;
            unsigned interval = i == sport::Rpm ? 40 : i == sport::Temperature ? 1000 : 100;
            app->cdsAddPropertyChangedEventHandler(name, interval, listener);
        }
        if (now - s.request >= 1000 && (!s.pending || now - s.request >= 3000) &&
            (s.reading.value == sport::Missing || int32_t(now - s.time) >= 1000)) {
            BasicString<char> name(sport::property[i]);
            s.request = now;
            s.pending = true;
            app->cdsGetPropertyAsync(name, listener);
        }
        if (int32_t(now - s.time) > 3000) continue;
        switch (i) {
        case sport::Rpm:
            f.rpm = s.reading.value;
            break;
        case sport::Gear:
            f.gear = s.reading.value;
            break;
        case sport::Temperature:
            f.engine = s.reading.value;
            f.oil = s.reading.second;
            break;
        case sport::Torque:
            f.torque = s.reading.value;
            break;
        case sport::Speed:
            speed = s.reading.value;
            break;
        case sport::Acceleration:
            f.lateral = s.reading.value;
            f.longitudinal = s.reading.second;
            break;
        }
    }
    f.torque = sport::outputTorque(f.torque, speed, f.gear);
    return f;
}
void release() {
    if (channel) munmap(channel, sizeof(*channel));
    channel = 0;
    if (path[0]) shm_unlink(path);
    path[0] = 0;
}
void requestRelease(sport::Intervention reason) {
    if (child <= 0 || !channel) return;
    if (stopping) {
        if (sport::relinquishOnly(reason)) {
            yielded = reason;
            channel->intervention = reason;
            sport::barrier();
        }
        return;
    }
    stopping = true;
    releaseNotice = true;
    stopTime = sport::now();
    if (sport::relinquishOnly(channel->intervention))
        reason = sport::Intervention(channel->intervention);
    yielded = reason;
    channel->intervention = reason;
    sport::barrier();
    channel->stopRequested = 1;
    sport::barrier();
    kill(child, SIGTERM);
}
bool stopAction(void*, const Parcel&) {
    session.requested = false;
    requestRelease(sport::Clear);
    if (child <= 0) status("HUD stopped");
    return true;
}
void tick(void*);
void noop(void*) {}
static void* taskTable[] = {0, 0, reinterpret_cast<void*>(noop), reinterpret_cast<void*>(noop),
                            reinterpret_cast<void*>(tick)};
static void** task = taskTable + 2;
void schedule() {
    if (!scheduled) {
        scheduled = true;
        app->post(reinterpret_cast<Runnable*>(&task), 100);
    }
}
bool launch(const sport::Frame& initial) {
    int fd = sport::createChannel(path);
    if (fd < 0) {
        path[0] = 0;
        label(30, "Unable to open vehicle data channel.");
        return false;
    }
    if (!ftruncate(fd, sizeof(sport::Channel))) channel = sport::mapChannel(fd);
    close(fd);
    if (!channel) {
        release();
        label(30, "Unable to share vehicle data.");
        return false;
    }
    uint32_t t = sport::now();
    channel->selfTest = selfTest;
    channel->publish(initial, t);
    char owner[20];
    snprintf(owner, sizeof(owner), "%ld", long(getpid()));
    char* args[] = {const_cast<char*>(helper), const_cast<char*>("--supervise"), owner, path, 0};
    int flags = O_CREAT | O_TRUNC | O_WRONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int log = open("/dev/shmem/sport-hud.log", flags, 0600);
    int input = open("/dev/null", O_RDONLY);
    int error = errno;
    if (log >= 0 && input >= 0) {
        // The HMI preloads graphics wrappers that expect its kdMain symbol.
        // Start the standalone Screen client with its own runtime environment.
        char paths[] = "PATH=/proc/boot:/bin:/usr/bin";
        char libraries[] =
            "LD_LIBRARY_PATH=/boot/lib:/lib:/usr/lib:/opt/os/lib:/opt/sys/lib:/opt/core/lib:/"
            "opt/car/lib:/lib/graphics/omap5430";
        char* environment[] = {paths, libraries, 0};
        int descriptors[] = {input, log, log};
        struct inheritance inherit = {};
        inherit.flags = SPAWN_SETSIGDEF | SPAWN_SETSIGMASK;
        sigfillset(&inherit.sigdefault);
        sigemptyset(&inherit.sigmask);
        child = spawn(helper, 3, descriptors, &inherit, args, environment);
        error = errno;
    }
    printf("[SportHUD] launch pid=%ld log=%d input=%d errno=%d\n", long(child), log, input,
           child > 0 ? 0 : error);
    fflush(0);
    if (log >= 0) close(log);
    if (input >= 0) close(input);
    if (child <= 0) {
        release();
        label(30, "Could not launch HUD renderer.");
        return false;
    }
    stopping = shown = false;
    yielded = sport::Clear;
    launchedAt = t;
    status(selfTest ? "Testing HUD link..." : "Connecting to HUD...");
    return true;
}
bool start(void* action, const Parcel&) {
    if (session.requested || child > 0) return true;
    uint32_t t = sport::now();
    for (unsigned i = 0; i < sport::SignalCount; ++i) {
        samples[i].reading.value = samples[i].reading.second = sport::Missing;
        samples[i].pending = false;
        samples[i].request = t - 1000;
    }
    external = sport::Clear;
    events = sport::RecoveryLog();
    selfTest = reinterpret_cast<uintptr_t>(action) == 69;
    requestedAt = t;
    cancelled = 0;
    lastCheck = t - 500;
    session.start(t, settings.resume && !selfTest);
    status("Checking HUD...");
    schedule();
    return true;
}
// The native CDS service sends some states only when they change. Re-read
// quiet properties every second and require fresh values before using them.
bool available(sport::Signal signal, uint32_t t) {
    const Sample& sample = samples[signal];
    return sample.reading.value != sport::Missing && int32_t(t - sample.time) <= 3000;
}
bool carDataReady(uint32_t t) {
    return available(sport::Gear, t) && available(sport::Guidance, t) && available(sport::Parking, t);
}
void reap(uint32_t now) {
    int code = 0;
    pid_t done = waitpid(child, &code, WNOHANG);
    bool gone = done < 0 && errno == ECHILD && kill(child, 0) < 0 && errno == ESRCH;
    if (done != child && !gone) return;
    sport::barrier();
    int rc = channel ? int(channel->resultPlusOne) - 1 : -1;
    if (rc < 0 && done == child && WIFEXITED(code)) rc = WEXITSTATUS(code);
    if (stopping && done == child && WIFSIGNALED(code) && WTERMSIG(code) == SIGTERM) rc = 130;
    const bool verified = selfTest && channel && channel->linkVerified && !channel->posted &&
                          !channel->stopRequested && !channel->intervention && !stopping &&
                          carDataReady(now) && samples[sport::Gear].reading.value == 3 &&
                          session.priority(producers.poll(false)) == sport::Clear;
    printf("[SportHUD] supervisor ended rc=%d test=%d link=%d\n", rc, int(selfTest), int(verified));
    fflush(stdout);
    release();
    child = -1;
    stopping = shown = false;
    lastCheck = now - 500;
    if (sport::cleanupFailed(rc) || (rc >= 128 && rc != 130)) {
        session.requested = false;
        status("Cleanup failed. Check log.");
    } else if (cancelled) {
        session.requested = false;
        status(cancelled);
    } else if (selfTest) {
        session.requested = false;
        status(rc ? sport::resultLabel(rc) : verified ? "HUD link OK 277x160" : "Test interrupted");
    } else if (yielded != sport::Clear && sport::handoffExit(rc)) {
        status(reasonText(yielded));
    } else if (!session.requested) {
        status("HUD stopped");
    } else if (session.retry(rc, now)) {
        status("Retrying HUD...");
    } else {
        status(sport::resultLabel(rc));
    }
}

void cancelSession(const char* message, sport::Intervention reason) {
    cancelled = message;
    session.requested = false;
    if (child > 0)
        requestRelease(reason);
    else
        status(message);
}
void tick(void*) {
    scheduled = false;
    if (!app) return;
    uint32_t now = sport::now();
    if (child > 0) reap(now);
    if (session.requested) {
        sport::Frame frame = snapshot(now);
        if (now - lastCheck >= 500) {
            external = producers.poll(child > 0);
            lastCheck = now;
        }
        sport::Intervention reason = session.priority(external);
        const bool known = carDataReady(now);
        const int guidance =
            available(sport::Guidance, now) ? samples[sport::Guidance].reading.value : sport::Missing;
        if (guidance == sport::Missing && !sport::relinquishOnly(reason)) reason = sport::Uncertain;
        if (!known && reason == sport::Clear) reason = sport::DataGap;
        events.sample(now, reason, external, guidance, frame.gear,
                      available(sport::Parking, now) ? samples[sport::Parking].reading.value
                                                     : sport::Missing,
                      frame.rpm, shown,
                      guidance == sport::Missing || int32_t(now - samples[sport::Guidance].time) < 0
                          ? 0
                          : now - samples[sport::Guidance].time);
        if (!selfTest) session.engine(frame.rpm, frame.gear, now);
        if (selfTest && known && (reason != sport::Clear || frame.gear != 3)) {
            cancelSession(reason != sport::Clear ? reasonText(reason) : "Test requires Park", reason);
        } else if (!known && (selfTest || !session.automatic)) {
            if (child > 0 || now - requestedAt >= 15000)
                cancelSession("Car data unavailable",
                              !available(sport::Guidance, now) ? sport::OtherApp : reason);
            else
                status("Waiting for car data");
        } else {
            session.update(reason, now);
            if (reason != sport::Clear) {
                requestRelease(reason);
                status(!known ? "Waiting for car data" : reasonText(reason));
            } else if (child <= 0) {
                if (session.ready(now)) {
                    if (!launch(frame)) session.requested = false;
                } else {
                    status(session.waitForStart ? "Waiting for engine" : "Waiting to resume");
                }
            } else if (!stopping && channel) {
                channel->publish(frame, sport::now());
                if (channel->posted && !shown) {
                    shown = true;
                    printf("[SportHUD] first frame posted\n");
                    fflush(stdout);
                    status("HUD active");
                }
                if (shown && now - launchedAt >= 30000) session.retries = 0;
                if (!shown && now - launchedAt >= 20000) cancelSession("HUD check timed out", sport::Clear);
            }
        }
    }
    if (stopping && yielded == sport::Clear) {
        if (releaseNotice) {
            releaseNotice = false;
            printf("[SportHUD] release requested\n");
            fflush(stdout);
        }
        status(now - stopTime >= 10000 ? "Waiting for cleanup" : "Releasing HUD...");
    }
    if (session.requested || child > 0) schedule();
}
bool initialize(PluginApp* self) {
    static const unsigned ids[] = {21, 22, 23, 24, 25, 26, 27, 28, 29, 68, 69};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(*ids); ++i) {
        unsigned id = ids[i];
        Action action = {reinterpret_cast<void*>(uintptr_t(id)), id == 21 || id == 69 ? start
                                                                 : id == 22           ? stopAction
                                                                                      : adjust};
        self->addHandler(id, action);
    }
    for (int i = 0; i < sport::MenuCount; ++i) {
        unsigned id = 60 + sport::menuLayouts[i];
        Action action = {reinterpret_cast<void*>(uintptr_t(id)), adjust};
        self->addHandler(id, action);
    }
    if (!self->onInit()) return false;
    app = self;
    ++appGeneration;
    settings = sport::diesel();
    prefs = access("/var/opt/hmi/data/rw", F_OK) == 0 ? stockPrefs : simulationPrefs;
    FILE* f = fopen(prefs, "r");
    if (f) {
        char line[128];
        if (fgets(line, sizeof(line), f) && fgetc(f) == EOF) settings = sport::parseSettings(line);
        fclose(f);
    }
    if (!sport::selectable(settings.layout)) settings.layout = sport::Classic;
    saved = true;
    currentStatus[0] = 0;
    describeSettings();
    status(child > 0 ? "Releasing HUD..." : "Ready");
    if (child > 0) schedule();
    printf("[SportHUD] initialized\n");
    fflush(stdout);
    return true;
}
void finalize(PluginApp* self) {
    session.requested = false;
    requestRelease(sport::Clear);
    release();
    memset(subscribed, 0, sizeof(subscribed));
    scheduled = false;
    app = 0;
    self->onFinalize();
}
PluginApp* create(IDispatcher& dispatcher, const char* name, const Bundle& params, const Bundle& config) {
    PluginApp* a = new PluginApp(dispatcher, BasicString<char>(name ? name : "SportHUD"), 1, 0, Interface1,
                                 params, config);
    void** base = *reinterpret_cast<void***>(a);
    memcpy(table, base - 2, sizeof(table));
    table[2 + 22] = reinterpret_cast<void*>(initialize);
    table[2 + 23] = reinterpret_cast<void*>(finalize);
    *reinterpret_cast<void***>(a) = table + 2;
    return a;
}
void destroy(void* a) {
    if (a) reinterpret_cast<void (*)(void*)>((*reinterpret_cast<void***>(a))[1])(a);
}
} // namespace
extern "C" {
struct Descriptor {
    uint16_t major, minor;
    const char *name, *vendor;
    unsigned version;
    bmw::PluginApp* (*make)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*drop)(void*);
};
__attribute__((visibility("default"))) Descriptor pluginAppInfo = {1, 0,      "Sport HUD", "ryseek",
                                                                   1, create, destroy};
}
