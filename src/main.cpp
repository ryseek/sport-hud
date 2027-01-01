// NBT Manager background app. The renderer runs from NBT_ASSETS_DIR and
// shares the factory navigation video channel with Android Auto.
#include "most_session.hpp"
#include "most_route.hpp"
#include "diagnostics.hpp"
#include "producers.hpp"
#include "recovery_log.hpp"
#include "release_state.hpp"
#include "guidance_tap.hpp"
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

namespace {
using namespace sport;
volatile sig_atomic_t stopping;
void stop(int) {
    stopping = 1;
}

bool matches(const char* value, const char* expected) {
    return value && !strcmp(value, expected);
}
void status(const char* message) {
    static char last[25];
    static unsigned sequence;
    if (!strcmp(last, message)) return;
    snprintf(last, sizeof(last), "%.24s", message);
    printf("Sport HUD: %s\n", last);
    fflush(0);
    if (!matches(getenv("NBT_STATUS_FD"), "5")) return;
    char line[48];
    int n = snprintf(line, sizeof(line), "%u %s\n", ++sequence, last);
    if (lseek(5, 0, SEEK_SET) == 0 && write(5, line, n) == n) ftruncate(5, n);
}

struct Renderer {
    char name[64];
    Channel* channel;
    pid_t pid;
    uint32_t started;
    Transport detected;
    bool marked;

    void release() {
        if (channel) munmap(channel, sizeof(*channel));
        if (name[0]) shm_unlink(name);
        channel = 0;
        pid = 0;
        name[0] = 0;
    }

    bool launch(char* helper, const Frame& initial, uint32_t t, bool selfTest, Transport output,
                DisplayOptions display) {
        int fd = createChannel(name);
        if (fd < 0) {
            perror("HUD_CHECK create channel");
            return false;
        }
        if (!ftruncate(fd, sizeof(Channel))) channel = mapChannel(fd);
        close(fd);
        if (!channel) {
            puts("HUD_CHECK map channel failed");
            release();
            return false;
        }
        channel->selfTest = selfTest;
        channel->display = display;
        marked = false;
        channel->publish(initial, t);
        char owner[24], action[] = "--supervise", most[] = "--most", nbt[] = "--6wb-nbt",
                        classic[] = "--6wb-classic", automatic[] = "--auto", f11[] = "--6wa-f11";
        detected = output;
        snprintf(owner, sizeof(owner), "%ld", long(getpid()));
        char* args[] = {helper,
                        output == F11Wa       ? f11
                        : output == Auto      ? automatic
                        : output == WbNbt     ? nbt
                        : output == WbClassic ? classic
                        : output              ? most
                                              : action,
                        owner, name, 0};
        // Keep the Manager lease, heartbeat, status and HMI graphics
        // preloads out of the supervised Screen client.
        char path[] = "PATH=/proc/boot:/bin:/usr/bin";
        char libs[] = "LD_LIBRARY_PATH=/boot/lib:/lib:/usr/lib:/opt/os/lib:/opt/sys/lib:/opt/core/lib:/"
                      "opt/car/lib:/lib/graphics/omap5430";
        char* env[] = {path, libs, 0};
#ifdef __QNXNTO__
        int fds[] = {0, 1, 2, 6}; // Only the MOST renderer receives descriptor 6 as fd 3.
        struct inheritance inherit = {};
        inherit.flags = SPAWN_SETSIGDEF | SPAWN_SETSIGMASK;
        sigfillset(&inherit.sigdefault);
        sigemptyset(&inherit.sigmask);
        pid = spawn(helper, output ? 4 : 3, fds, &inherit, args, env);
#else
        posix_spawn_file_actions_t actions;
        int error = posix_spawn_file_actions_init(&actions);
        if (!error) {
            if (output) error = posix_spawn_file_actions_adddup2(&actions, 6, 3);
            if (!error) error = posix_spawn(&pid, helper, &actions, 0, args, env);
            posix_spawn_file_actions_destroy(&actions);
        }
        if (error) {
            errno = error;
            pid = -1;
        }
#endif
        if (pid <= 0) {
            perror("HUD_CHECK start supervisor");
            release();
            return false;
        }
        started = t;
        return true;
    }

    void interrupt(Intervention reason) {
        if (!channel) return;
        if (!channel->stopRequested || relinquishOnly(reason)) channel->intervention = reason;
        barrier();
        if (!channel->stopRequested) {
            channel->stopRequested = 1;
            barrier();
            kill(pid, SIGTERM);
        }
    }

    enum { Pending = -2 };
    int reap() {
        if (!channel) return Pending;
        // A process exit may precede the final heartbeat. A marker is
        // advisory only. In particular it never authorizes a Vector
        // session to touch a previous session's bitmap.
        if (channel->hybridPosted && !marked) {
            ReleaseState().mark();
            marked = true;
        }
        int code = 0;
        pid_t done = waitpid(pid, &code, WNOHANG);
        if (done == 0 || (done < 0 && errno == EINTR)) return Pending;
        barrier();
        int rc = channel->resultPlusOne           ? int(channel->resultPlusOne) - 1
                 : done == pid && WIFEXITED(code) ? WEXITSTATUS(code)
                                                  : -1;
        bool yielded = channel->intervention != Clear;
        if (detected == Auto && channel->linkVerified) {
            unsigned profile = channel->mostProfile;
            if (profile >= F30Wa && profile <= WbClassic)
                detected = Transport(profile);
            else if (!rc)
                rc = ChooseTransport;
        }
        if (yielded && done == pid && WIFSIGNALED(code) && WTERMSIG(code) == SIGTERM) rc = 130;
        if (channel->selfTest && rc == 0 &&
            (!channel->linkVerified || channel->posted || channel->stopRequested || yielded))
            rc = TestInterrupted;
        if (channel->hybridPosted) {
            if (channel->hybridPosted == Channel::HybridDisplayed && channel->linkVerified && channel->stopRequested &&
                !yielded && (rc == 0 || rc == Cancelled)) {
                ReleaseState().reset();
            } else if (!marked)
                ReleaseState().mark();
        }
        printf("HUD_CHECK supervisor=%d verified=%u posted=%u intervention=%u\n", rc, channel->linkVerified,
               channel->posted, channel->intervention);
        release();
        return rc;
    }
};

struct App {
    manager::Telemetry data;
    Settings settings;
    Session session;
    Renderer worker;
    uint32_t began, lastPoll, lastSettings;
    Intervention external;
    ProducerWatch producers;
    RecoveryLog events;
    MostSession most;
    const char* abortMessage;
    bool acquiredData, selfTest, finished, mostAvailable, observe, clearRequested;
    mosthud::Observer observer;
    Transport output;
    DisplayOptions display;
    int abortCode;

    // Manager only shows a status for a running app. Keep the final test
    // result visible until Stop, with the display lease and alias released.
    void finish(int rc, const char* message) {
        finished = true;
        printf("HUD_CHECK mode=%s result=%s code=%d reason=%s\n", selfTest ? "self-test" : "display",
               rc == WaUnverified ? "unverified"
               : rc == 0          ? "pass"
                                  : "failed",
               rc, message);
        status(message);
        if (rc == WaUnverified)
            puts("HUD_CHECK action=Stop. Confirm F30 6WA hardware before a parked display test.");
        else if (rc)
            puts("HUD_CHECK action=Stop and restart after resolving the reported cause");
    }

    const char* missingData(uint32_t t) const {
        if (data.samples[Guidance].get(t, true).value == Missing) return "No guidance data";
        if (data.samples[Parking].get(t).value == Missing) return "No parking data";
        if (data.samples[Gear].get(t).value == Missing) return "No gear data";
        return "No RPM data";
    }

    void completed(int rc, bool yielded, uint32_t t) {
        if (cleanupFailed(rc) || rc == MostHidden) {
            finish(rc, resultLabel(rc));
        } else if (abortCode) {
            finish(abortCode, abortMessage ? abortMessage : resultLabel(abortCode));
        } else if (selfTest) {
            if (yielded && !rc) rc = TestInterrupted;
            finish(rc, rc                             ? resultLabel(rc)
                       : worker.detected == F11Wa     ? "F10 6WA sizes OK"
                       : display.waBitmap             ? "6WA hybrid sizes OK"
                       : worker.detected == WbNbt     ? "6WB NBT sizes OK"
                       : worker.detected == WbClassic ? "6WB Classic sizes OK"
                       : output                       ? "6WA vector sizes OK"
                                                      : "HUD link OK 277x160");
        } else if (output) {
            // The one-shot registry records were consumed by the first
            // renderer. Reacquire them only on a fresh Manager launch.
            finish(rc, resultLabel(rc));
        } else if (yielded && handoffExit(rc)) {
            // Normal priority handoff. Session decides when to resume.
        } else if (session.retry(rc, t)) {
            status(session.waitForStart ? "Waiting for engine" : "Retrying HUD");
        } else {
            finish(rc ? rc : LinkFailed, resultLabel(rc ? rc : LinkFailed));
        }
    }

    void start(const char* dir, uint32_t t) {
        began = t;
        lastPoll = lastSettings = t - 1000;
        if (clearRequested) {
            if (ReleaseState().pending())
                finish(MostHidden, "Check old Hybrid layer");
            else
                finish(0, "Select display to start");
            return;
        }
        if (observe) {
            session.start(t, false);
            int flags = matches(getenv("NBT_MOST_FD"), "6") ? fcntl(6, F_GETFL) : -1;
            if (flags < 0 || fcntl(6, F_SETFL, flags | O_NONBLOCK)) {
                finished = true;
                status(resultLabel(NoMost));
            } else {
                puts("HUD_OBSERVE start seconds=120 read_only=1");
                status("Watching HUD routing");
            }
            return;
        }
        data.mostGears = output != Video;
        data.prime(dir, t);
        session.start(t, settings.resume);
        if (output) {
            data.update(dir, Speed, t - 3001);
            data.update(dir, Rpm, t - 3001);
            mostAvailable = matches(getenv("NBT_MOST_FD"), "6") && fcntl(6, F_GETFL) >= 0;
            if (!mostAvailable && output != Auto) {
                finish(NoMost, resultLabel(NoMost));
                return;
            }
        }
        printf("HUD_CHECK start mode=%s transport=%s\n", selfTest ? "self-test" : "display",
               transportName(output));
        status(output == Auto ? "Detecting HUD" : "Waiting for car data");
    }

    bool mostReady(uint32_t t, int rc) {
        const MostSession::Cause cause = MostSession::assess(data, t, external, selfTest);
        const bool uncertain = external != Clear || data.samples[Guidance].get(t, true).value != 0;
        const Intervention why = uncertain ? Uncertain : cause == MostSession::Ready ? Clear : DataGap;
        Channel* channel = worker.channel;
        if (rc != Renderer::Pending) {
            if (!stopping) {
                if (selfTest && (!rc || rc == WaUnverified) &&
                    (cause != MostSession::Ready || most.holding))
                    rc = TestInterrupted;
                completed(rc, false, t);
            }
            return false;
        }
        if (stopping || (channel && channel->stopRequested)) {
            worker.interrupt(why);
            return false;
        }
        const bool changed = most.cause != cause;
        const bool held = most.holding;
        const MostSession::Decision action =
            most.check(cause, t, t - began, channel != 0, settings.resume, selfTest);
        if (channel && action != MostSession::Proceed) {
            // Do not touch the previous picture until ownership is stable again.
            if (channel->mostPause != Uncertain) channel->mostPause = why == Clear ? DataGap : why;
            barrier();
            channel->published = t; // Keep monitoring the socket without publishing an invalid frame.
        }
        if (changed || action == MostSession::End || (action == MostSession::Proceed && (!channel || held)))
            MostSession::report(data, t, cause,
                                action == MostSession::End       ? "end"
                                : action == MostSession::Proceed ? (channel ? "resume" : "probe")
                                : channel                        ? "pause"
                                                                 : "startup",
                                external);
        if (action == MostSession::End) {
            abortCode = most.failure();
            abortMessage = cause == MostSession::Ready ? "Car data unstable" : MostSession::label(cause);
            if (!channel)
                finish(abortCode, abortMessage);
            else
                worker.interrupt(why == Clear ? DataGap : why);
            return false;
        }
        if (action == MostSession::Wait) {
            if (channel || t - began >= MostSession::Warmup) {
                char text[25];
                snprintf(text, sizeof(text), "Wait: %.18s", MostSession::label(cause));
                status(text);
            }
            return false;
        }
        acquiredData = true;
        return true;
    }

    void tick(char* helper, const char* dir, const char* file, uint32_t t, bool videoOffered) {
        if (finished) return;
        if (observe) {
            bool lost = false;
            for (unsigned i = 0; i < 64 && !stopping; ++i) {
                uint8_t packet[4121];
                ssize_t n = read(6, packet, sizeof(packet));
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) break;
                if (n <= 0 || n >= ssize_t(sizeof(packet))) {
                    lost = true;
                    break;
                }
                observer.receive(packet, int(n));
            }
            if (lost || stopping || t - began >= 120000) {
                printf("HUD_OBSERVE end swaps=%u gaps=%u rows=%u lost=%d\n", observer.swaps, observer.gaps,
                       observer.rows, int(lost));
                status(lost ? "MOST link lost" : "Save Sport HUD log");
                finished = true;
            }
            return;
        }
        bool yielded = worker.channel && worker.channel->intervention != Clear;
        int rc = worker.reap();
        if (stopping && (rc == MostHidden || rc == MostBusy || rc == MostLost)) {
            printf("HUD_CHECK stop=unconfirmed code=%d reason=%s\n", rc, resultLabel(rc));
            status(resultLabel(rc));
        }
        if (t - lastSettings >= 500) {
            bool clear = false;
            DisplayOptions next = {};
            Transport profile = Auto;
            if (!manager::readSettings(file, settings, false, 0, &profile, 0, &next, &clear)) {
                settings.palette = false;
            } else if (!selfTest && !stopping) {
                // A Manager Stop can take the MOST pump down before SIGTERM.
                // Latch the user's request and let the existing renderer
                // withdraw its own picture while Manager is still polling.
                const bool changed =
                    next.waBitmap != display.waBitmap || next.waNative != display.waNative;
                if (clear || (output == F30Wa && profile == F30Wa && changed)) clearRequested = true;
            }
            session.automatic = settings.resume;
            lastSettings = t;
        }
        data.update(dir, Rpm, t);
        if (t - lastPoll >= 100 || stopping || (selfTest && rc != Renderer::Pending)) {
            for (int i = Gear; i < SignalCount; ++i) data.update(dir, Signal(i), t);
            external = producers.poll(!output && worker.pid > 0);
            lastPoll = t;
        } else if (output) {
            // Sample the MOST display conditions on the same tick as RPM.
            // A shift can otherwise start a frame with the previous gear.
            data.update(dir, Gear, t);
            data.update(dir, Speed, t);
            data.update(dir, Parking, t);
            data.update(dir, Context, t);
            data.update(dir, Guidance, t);
        }
        if (clearRequested && !stopping) {
            if (worker.channel) {
                const int nav = data.samples[Guidance].get(t, true).value;
                worker.channel->liveClear = 1;
                worker.interrupt(external == Clear && nav == 0 ? Clear : Uncertain);
                status("Releasing HUD");
            } else if (rc == Renderer::Pending) {
                finish(0, "No active HUD");
            } else if (rc == 0 || rc == Cancelled) {
                if (!yielded && worker.detected == F30Wa && ReleaseState().pending()) {
                    puts("HUD_CHECK previous_hybrid=unconfirmed action=Check windshield before restart");
                    finish(MostHidden, "Check old Hybrid layer");
                } else
                    finish(0, yielded ? "HUD handed off" : "HUD released");
            } else {
                finish(rc, resultLabel(rc));
            }
            return;
        }
        // Auto waits passively during the normal car-data warmup. Keep fd 6's
        // one-shot registry intact for the MOST renderer. A late offer can
        // resolve a registry timeout only if no terminal was found. Never
        // switch a live renderer or retry a refusal on a different transport.
        if (output == Auto && !worker.channel && !stopping && !abortCode &&
            (rc == Renderer::Pending || rc == NoTerminal)) {
            if (videoOffered) {
                printf("HUD_AUTO selected=video evidence=B009 elapsed_ms=%u\n", t - began);
                output = Video;
                data.mostGears = false;
                data.update(dir, Gear, t);
                rc = Renderer::Pending;
                acquiredData = false;
                external = producers.poll(false);
            } else if (!mostAvailable || rc == NoTerminal) {
                mostAvailable = false;
                if (t - began >= MostSession::Startup) finish(ChooseTransport, "Choose HUD profile");
                return;
            }
        }
        if (output) {
            if (!mostReady(t, rc)) return;
        } else if (!videoReady(t, rc, yielded))
            return;
        Frame frame = data.snapshot(t, settings);
        if (!worker.channel) {
            if (!worker.launch(helper, frame, t, selfTest, output, display)) {
                finish(95, "Renderer start failed");
            } else
                status(output == Auto ? "Detecting HUD"
                       : selfTest     ? "Testing HUD link"
                                      : "Connecting to HUD");
        } else if (!worker.channel->stopRequested) {
            worker.channel->publish(frame, t);
            if (worker.channel->mostPause) {
                barrier();
                worker.channel->mostPause = Clear;
                if (!worker.channel->posted) worker.started = t;
                status(selfTest ? "Resuming HUD check" : "Resuming HUD");
                return;
            }
            if (output && worker.channel->routeWait) {
                if (!settings.resume && !selfTest) {
                    abortCode = ClusterRoute;
                    worker.interrupt(Clear);
                }
                status(worker.channel->routeWait == 2 ? "Checking HUD route" : "Enable HUD navigation");
            } else if (worker.channel->posted) {
                bool fixed = output == F30Wa && !worker.channel->linkVerified;
                bool chart = frame.settings.palette && worker.channel->linkVerified &&
                             worker.channel->mostProfile == F30Wa;
                if (output && worker.channel->mostShown != Channel::presentation(frame, chart)) {
                    status("Updating HUD");
                } else if (chart) {
                    status("6WA colour palette");
                } else if (output == Auto || fixed || display.waBitmap) {
                    char text[25];
                    snprintf(text, sizeof(text), "%s %s",
                             fixed              ? "6WA fixed"
                             : display.waBitmap ? "6WA hybrid"
                                                : transportName(Transport(worker.channel->mostProfile)),
                             layoutNames[settings.layout]);
                    status(text);
                } else
                    status(layoutNames[settings.layout]);
                if (t - worker.started >= 30000) session.retries = 0;
            } else if (t - worker.started >= (output ? 45000u : 20000u)) {
                abortCode = TimedOut;
                worker.interrupt(Clear);
                status("Stopping HUD check");
            }
        }
    }

    bool videoReady(uint32_t t, int rc, bool yielded) {
        bool known = data.observe(session, t);
        Intervention why = session.priority(external);
        const int guidance = data.samples[Guidance].get(t, true).value;
        const int gear = data.samples[Gear].get(t).value;
        const int rpm = data.samples[Rpm].get(t).value;
        if (data.camera && !relinquishOnly(why)) why = ParkingView;
        if (guidance == Missing && !relinquishOnly(why)) why = Uncertain;
        if (!known && why == Clear) why = DataGap;
        events.sample(t, why, external, guidance, gear, data.samples[Parking].get(t).value, rpm,
                      worker.channel && worker.channel->posted,
                      guidance == Missing ? 0 : t - data.samples[Guidance].changed);
        if (!selfTest && acquiredData) session.engine(rpm, gear, t);
        if (rc != Renderer::Pending && !stopping) {
            if (selfTest && !rc && (!known || why != Clear || data.samples[Gear].get(t).value != 3))
                rc = TestInterrupted;
            completed(rc, yielded, t);
            if (finished) return false;
        }
        if (stopping || !session.requested) {
            worker.interrupt(why);
            return false;
        }
        // The plugin rescans requests each second. Wait through the first
        // scan and its next refresh before accepting shared snapshots.
        if (!acquiredData) {
            if (t - began < 2200) return false;
            if (!known) {
                if (selfTest && t - began >= 15000)
                    finish(StaleChannel, missingData(t));
                else if (!selfTest)
                    status(missingData(t));
                return false;
            }
            acquiredData = true;
            if (!selfTest) session.engine(rpm, gear, t);
            printf("HUD_CHECK data=ok gear=available pdc=available guidance=available rpm=%s\n",
                   data.samples[Rpm].get(t).value == Missing ? "missing" : "available");
        }
        // Self-test is a single parked check. A competing user or loss
        // of a required car signal cancels it, with no automatic retry.
        if (selfTest && (!known || why != Clear || data.samples[Gear].get(t).value != 3)) {
            int failure = !known ? StaleChannel : gear != 3 ? NotParked : Busy;
            if (!worker.channel) {
                const char* message = !known                 ? missingData(t)
                                      : failure == NotParked ? resultLabel(failure)
                                      : why == Factory       ? "BMW guidance active"
                                      : why == ParkingView   ? "Parking view active"
                                                             : reasonText(why);
                finish(failure, message);
            } else {
                abortCode = failure;
                worker.interrupt(why);
            }
            return false;
        }
        session.update(why, t);
        if (why != Clear) {
            worker.interrupt(why);
            status(!known ? "Waiting for car data" : reasonText(why));
            return false;
        }
        if (!worker.channel && !session.ready(t)) {
            if (!selfTest) status(session.waitForStart ? "Waiting for engine" : "Waiting to resume");
            return false;
        }
        return true;
    }
};

int run(int argc, char** argv) {
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc != 5 || !matches(argv[1], "--ready-fd") || !matches(argv[2], "3") ||
        !matches(argv[3], "--lease-fd") || !matches(argv[4], "4"))
        return 2;
    const bool check = matches(getenv("NBT_LAUNCH"), "check");
    const char* dir = getenv("NBT_CDS_DIR");
    const char* file = getenv("NBT_SETTINGS_FILE");
    const char* assets = getenv("NBT_ASSETS_DIR");
    if (!assets || !file || (!check && (!matches(getenv("NBT_LAUNCH"), "user") || !dir))) return 2;
    signal(SIGTERM, stop);
    signal(SIGINT, stop);
    signal(SIGHUP, stop);
    signal(SIGPIPE, SIG_IGN);
    struct flock lease = {};
    lease.l_type = F_RDLCK;
    lease.l_whence = SEEK_SET;
    if (fcntl(4, F_SETLK, &lease)) return 3;
    for (int fd = 3; fd <= 5; ++fd) fcntl(fd, F_SETFD, FD_CLOEXEC);
    App app = {};
    char helper[512];
    int n = snprintf(helper, sizeof(helper), "%s/sport-hud", assets);
    if (n <= 0 || n >= int(sizeof(helper)) || access(helper, X_OK) ||
        !manager::readSettings(file, app.settings, check, &app.selfTest, &app.output, &app.observe,
                               &app.display, &app.clearRequested)) {
        puts("Sport HUD: missing renderer or invalid Manager settings");
        return 4;
    }
    guidance::Tap diagnostics = {};
    if (!check) {
        app.start(dir, now());
        if (!app.clearRequested && !app.observe && (app.output == Video || app.output == Auto))
            diagnostics.start(getenv("NBT_TAP_FD"), now());
    }
    uint32_t last = now() - 1000;
    do {
        uint32_t t = now();
        if (!stopping && t - last >= 1000) {
            if (write(3, "R", 1) != 1) stopping = 1;
            last = t;
        }
        // An update probe must never claim the display or consume car data.
        if (!check) {
            if (!stopping) {
                unsigned port = app.worker.channel ? app.worker.channel->guidancePort : 0;
                diagnostics.poll(t, port,
                                 app.acquiredData && !app.finished && !app.selfTest &&
                                     app.session.automatic && app.session.ready(t));
            }
            app.tick(helper, dir, file, t, diagnostics.display.live(t));
        }
        if (!app.worker.pid && (stopping || (!check && !app.session.requested && !app.finished))) break;
        usleep(check || app.finished ? 100000 : 40000);
    } while (true);
    if (diagnostics.listening) diagnostics.monitor.report(now());
    return 0;
}
} // namespace

extern "C" int kdMain(int argc, char** argv) {
    return run(argc, argv);
}
int main(int argc, char** argv) {
    return run(argc, argv);
}
