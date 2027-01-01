// Emulator only. Act as the Manager parent and substitute a channel reader
// for the car's display supervisor. Never packaged or run on a head unit.
#include "bridge.hpp"
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>

extern "C" const unsigned char app_start[], app_end[];
__asm__(".pushsection .rodata\n.global app_start, app_end\n"
        "app_start:\n.incbin \"app\"\napp_end:\n.popsection\n");

namespace {
const char base[] = "/fs/sda0/hud-test";
char executable[] = "/fs/sda0/hud-test/app";

bool put(const char* name, const char* text, size_t size = 0) {
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", base, name);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0700);
    if (fd < 0) return false;
    if (!size) size = strlen(text);
    bool ok = write(fd, text, size) == ssize_t(size);
    close(fd);
    return ok;
}

bool setup() {
    if (mkdir(base, 0700) || chdir(base)) return false;
    if (!put("app", reinterpret_cast<const char*>(app_start), app_end - app_start)) return false;
    return !symlink("/proc/boot/screen-test", "sport-hud") &&
           put("settings", "NBTVALUES1\nlayout=gauges\ngauges=output\naccent=m-power\n"
                           "brightness=100\nmaximum=6000\nred=5000\nresume=on\n") &&
           put("nbt-bridge1-cds-navigation.guidanceStatus", "1 {\"guidanceStatus\":0}\n") &&
           put("nbt-bridge1-cds-driving.gear", "1 {\"gear\":3}\n") &&
           put("nbt-bridge1-cds-sensors.PDCStatus", "1 {\"PDCStatus\":0}\n") &&
           put("nbt-bridge1-cds-engine.RPMSpeed", "1 {\"RPMSpeed\":840}\n");
}

int renderer(const char* name) {
    signal(SIGTERM, SIG_IGN);
    int fd = shm_open(name, O_RDWR, 0);
    sport::Channel* channel = sport::mapChannel(fd);
    if (!channel) return 22;
    close(fd);
    if (channel->selfTest) {
        if (channel->posted || channel->gear != 3 || channel->stopRequested) return 1;
        channel->linkVerified = 1;
        channel->resultPlusOne = 1;
        puts("PROBE link verified without posting");
        return 0;
    }
    for (int i = 0; i < 400 && !channel->stopRequested; ++i) {
        sport::Frame f;
        if (channel->read(f, sport::now())) {
            if (!channel->posted && f.gear == 3 && f.rpm == 840 && f.settings.layout == sport::Classic)
                channel->posted = 1;
            if (channel->posted && f.settings.layout == sport::MView && f.rpm == 1999 &&
                f.settings.brightness == 80 && f.settings.color == 1 && access("updated", F_OK))
                put("updated", "ok");
        }
        usleep(25000);
    }
    printf("PROBE renderer posted=%u reason=%u\n", channel->posted, channel->intervention);
    if (channel->intervention == sport::Factory) put("yielded", "ok");
    channel->resultPlusOne = 1;
    return 0;
}

bool chooseLayout(const char* layout, bool selfTest = false) {
    char values[256];
    snprintf(values, sizeof(values),
             "NBTVALUES1\nlayout=%s\naccent=white\nbrightness=80\n"
             "maximum=6000\nred=5000\nresume=on\nmode=%s\ntransport=g30-video\npalette=off\n"
             "wb_layout=nbt\nwa_render=vector\nwa_fit=glass\n",
             layout, selfTest ? "self-test" : "display");
    return put("settings", values);
}

bool exercise(bool check, bool selfTest = false) {
    int heartbeat[2];
    if (pipe(heartbeat)) return false;
    int lease = open("lease", O_CREAT | O_RDWR, 0600);
    int status = open("status", O_CREAT | O_TRUNC | O_RDWR, 0600);
    int fds[] = {0, 1, 2, heartbeat[1], lease, status};
    char a[] = "--ready-fd", b[] = "3", c[] = "--lease-fd", d[] = "4";
    char* args[] = {executable, a, b, c, d, 0};
    setenv("NBT_LAUNCH", check ? "check" : "user", 1);
    setenv("LD_LIBRARY_PATH",
           "/boot/lib:/lib:/usr/lib:/opt/os/lib:/opt/sys/lib:/opt/core/lib:/"
           "opt/car/lib:/lib/graphics/omap5430",
           1);
    setenv("LD_PRELOAD", "libEGL_X.gpp.so:libGLESv2_X_FORWARD.gpp.so:libKD_X.gpp.so", 1);
    setenv("NBT_SETTINGS_FILE", "/fs/sda0/hud-test/settings", 1);
    setenv("NBT_ASSETS_DIR", base, 1);
    if (!check) {
        if (!chooseLayout("classic", selfTest)) return false;
        setenv("NBT_STATUS_FD", "5", 1);
        setenv("NBT_CDS_DIR", base, 1);
    }
    struct inheritance inherit = {};
    pid_t pid = spawn(executable, 6, fds, &inherit, args, 0);
    close(heartbeat[1]);
    if (pid <= 0) return false;
    fcntl(heartbeat[0], F_SETFL, O_NONBLOCK);
    unsigned beats = 0;
    bool locked = false, handedOff = false, ok = false;
    const char* names[] = {"Classic", "G-Meter", "Output", "Warm-up", "Shift", "M View"};
    const char* layouts[] = {"classic", "g-meter", "output", "warm-up", "shift", "m-view"};
    unsigned selected = 0;
    for (int i = 0; i < 300; ++i) {
        usleep(50000);
        char r;
        if (read(heartbeat[0], &r, 1) == 1 && r == 'R') ++beats;
        struct flock lock = {};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        if (!fcntl(lease, F_GETLK, &lock) && lock.l_type == F_RDLCK && lock.l_pid == pid) locked = true;
        char line[64] = {};
        int n = manager::readFile("status", line, sizeof(line));
        if (check) {
            if (n > 0) break;
            if (beats >= 4) {
                ok = true;
                break;
            }
        } else {
            // Manager's phone_runtime periodically republishes gear and
            // PDC. Simulate it and the ongoing idle RPM stream.
            if (i % 6 == 0) {
                char sample[80];
                snprintf(sample, sizeof(sample), "%d {\"gear\":3}\n", i + 2);
                put("nbt-bridge1-cds-driving.gear", sample);
                snprintf(sample, sizeof(sample), "%d {\"PDCStatus\":0}\n", i + 2);
                put("nbt-bridge1-cds-sensors.PDCStatus", sample);
                snprintf(sample, sizeof(sample), "%d {\"RPMSpeed\":%d}\n", i + 2, selected ? 1999 : 840);
                put("nbt-bridge1-cds-engine.RPMSpeed", sample);
            }
            if (i % 20 == 0) printf("PROBE menu %d %s\n", n, line);
            if (selfTest) {
                if (beats >= 4 && strstr(line, "HUD link OK 277x160")) {
                    ok = true;
                    break;
                }
                continue;
            }
            if (selected + 1 < sizeof(layouts) / sizeof(*layouts) && strstr(line, names[selected])) {
                if (!chooseLayout(layouts[++selected])) break;
            }
            if (!handedOff && selected == 5 && !access("updated", F_OK) && strstr(line, "M View"))
                handedOff = put("nbt-bridge1-cds-navigation.guidanceStatus", "2 {\"guidanceStatus\":1}\n");
            if (!access("yielded", F_OK) && strstr(line, "BMW guidance")) {
                ok = true;
                break;
            }
        }
        if (kill(pid, 0)) break;
    }
    kill(pid, SIGTERM);
    int code = 0;
    bool clean = waitpid(pid, &code, 0) == pid && WIFEXITED(code) && !WEXITSTATUS(code);
    printf("PROBE check=%d beats=%u lease=%d action=%d stopped=%d exit=%d\n", int(check), beats,
           int(locked), int(ok), int(clean), code);
    close(lease);
    close(status);
    close(heartbeat[0]);
    return ok && locked && clean && beats >= 3;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && !strcmp(argv[1], "--supervise")) return renderer(argv[3]);
    bool ok = setup() && exercise(true) && exercise(false, true) && exercise(false);
    if (ok)
        puts("HUD_SCREEN_OK Manager");
    else
        printf("FAIL Manager errno=%d\n", errno);
    fflush(0);
    return ok ? 0 : 1;
}
