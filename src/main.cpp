// NBT Manager background app. The renderer runs from NBT_ASSETS_DIR and
// shares the factory navigation video channel with Android Auto.
#include "bridge.hpp"
#include "diagnostics.hpp"
#include "producers.hpp"
#include "recovery_log.hpp"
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

    void release() {
        if (channel) munmap(channel, sizeof(*channel));
        if (name[0]) shm_unlink(name);
        channel = 0;
        pid = 0;
        name[0] = 0;
    }

    bool launch(char* helper, const Frame& initial, uint32_t t, bool selfTest, Transport output) {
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
        channel->publish(initial, t);
        char owner[24], action[] = "--supervise", most[] = "--most", nbt[] = "--6wb-nbt",
                        classic[] = "--6wb-classic", automatic[] = "--auto";
        detected = output;
        snprintf(owner, sizeof(owner), "%ld", long(getpid()));
        char* args[] = {helper,
                        output == Auto        ? automatic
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
    bool acquiredData, selfTest, finished;
    Transport output;
    int abortCode;

    // Manager only shows a status for a running app. Keep the final test
    // result visible until Stop, with the display lease and alias released.
    void finish(int rc, const char* message) {
        finished = true;
        printf("HUD_CHECK mode=%s result=%s code=%d reason=%s\n", selfTest ? "self-test" : "display",
               rc == 0 ? "pass" : "failed", rc, message);
        status(message);
    }

    const char* missingData(uint32_t t) const {
        if (data.samples[Guidance].get(t, true).value == Missing) return "No guidance data";
        if (data.samples[Parking].get(t).value == Missing) return "No parking data";
        if (data.samples[Gear].get(t).value == Missing) return "No gear data";
        if (output && data.samples[Speed].get(t).value == Missing) return "No speed data";
        return "No RPM data";
    }

    void completed(int rc, bool yielded, uint32_t t) {
        if (cleanupFailed(rc) || rc == MostHidden) {
            finish(rc, resultLabel(rc));
        } else if (abortCode) {
            finish(abortCode, resultLabel(abortCode));
        } else if (selfTest) {
            if (yielded && !rc) rc = TestInterrupted;
            finish(rc, rc                             ? resultLabel(rc)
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
        data.prime(dir, t);
        session.start(t, settings.resume);
        if (output) {
            data.update(dir, Speed, t - 3001);
            data.update(dir, Rpm, t - 3001);
            if (!matches(getenv("NBT_MOST_FD"), "6") || fcntl(6, F_GETFL) < 0) {
                finish(NoMost, resultLabel(output == Auto ? ChooseTransport : NoMost));
                return;
            }
        }
        printf("HUD_CHECK start mode=%s transport=%s\n", selfTest ? "self-test" : "display",
               transportName(output));
        status("Waiting for car data");
    }

    void tick(char* helper, const char* dir, const char* file, uint32_t t) {
        if (finished) return;
        bool yielded = worker.channel && worker.channel->intervention != Clear;
        int rc = worker.reap();
        if (t - lastSettings >= 500) {
            manager::readSettings(file, settings);
            session.automatic = settings.resume;
            lastSettings = t;
        }
        data.update(dir, Rpm, t);
        if (t - lastPoll >= 100 || (selfTest && rc != Renderer::Pending)) {
            for (int i = Gear; i < SignalCount; ++i) data.update(dir, Signal(i), t);
            external = producers.poll(!output && worker.pid > 0);
            lastPoll = t;
        }
        bool known = data.observe(session, t);
        Intervention why = session.priority(external);
        const int guidance = data.samples[Guidance].get(t, true).value;
        const int gear = data.samples[Gear].get(t).value;
        const int rpm = data.samples[Rpm].get(t).value;
        if (output) {
            const int speed = data.samples[Speed].get(t).value;
            if (speed == Missing || (!selfTest && rpm == Missing)) known = false;
            if (why == Clear && known &&
                (gear != 3 || speed != 0 || data.samples[Parking].get(t).value != 0))
                why = ParkingView;
        }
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
            if (finished) return;
        }
        if (stopping || !session.requested) {
            worker.interrupt(why);
            return;
        }
        // The plugin rescans requests each second. Wait through the first
        // scan and its next refresh before accepting shared snapshots.
        if (!acquiredData) {
            if (t - began < 2200) return;
            if (!known) {
                if ((selfTest || output) && t - began >= 15000)
                    finish(StaleChannel, missingData(t));
                else if (!selfTest)
                    status(missingData(t));
                return;
            }
            acquiredData = true;
            if (!selfTest) session.engine(rpm, gear, t);
            printf("HUD_CHECK data=ok gear=available pdc=available guidance=available rpm=%s\n",
                   data.samples[Rpm].get(t).value == Missing ? "missing" : "available");
        }
        // Self-test is a single parked check. A competing user or loss
        // of a required car signal cancels it, with no automatic retry.
        if ((selfTest || output) && (!known || why != Clear || data.samples[Gear].get(t).value != 3)) {
            int failure = !known                                                           ? StaleChannel
                          : gear != 3 || (output && data.samples[Speed].get(t).value != 0) ? NotParked
                                                                                           : Busy;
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
            return;
        }
        session.update(why, t);
        if (why != Clear) {
            worker.interrupt(why);
            status(!known ? "Waiting for car data" : reasonText(why));
            return;
        }
        Frame frame = data.snapshot(t, settings);
        if (!worker.channel) {
            if (!session.ready(t)) {
                if (!selfTest) status(session.waitForStart ? "Waiting for engine" : "Waiting to resume");
                return;
            }
            if (!worker.launch(helper, frame, t, selfTest, output)) {
                finish(95, "Renderer start failed");
            } else
                status(output == Auto ? "Detecting HUD"
                       : selfTest     ? "Testing HUD link"
                                      : "Connecting to HUD");
        } else if (!worker.channel->stopRequested) {
            worker.channel->publish(frame, t);
            if (worker.channel->posted) {
                if (output == Auto) {
                    char text[25];
                    snprintf(text, sizeof(text), "%s %s",
                             transportName(Transport(worker.channel->mostProfile)),
                             layoutNames[settings.layout]);
                    status(text);
                } else
                    status(layoutNames[settings.layout]);
                if (t - worker.started >= 30000) session.retries = 0;
            } else if (t - worker.started >= 20000) {
                abortCode = TimedOut;
                worker.interrupt(Clear);
                status("Stopping HUD check");
            }
        }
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
        !manager::readSettings(file, app.settings, check, &app.selfTest, &app.output)) {
        puts("Sport HUD: missing renderer or invalid Manager settings");
        return 4;
    }
    guidance::Tap diagnostics = {};
    if (!check) {
        app.start(dir, now());
        if (!app.output) diagnostics.start(getenv("NBT_TAP_FD"), now());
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
            app.tick(helper, dir, file, t);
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
