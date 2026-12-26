// NBT Evo windshield renderer. The same supervisor/lease as the AA map owns the
// temporary output address and the child. All signals originate in the HMI.
#include "channel.hpp"
#include "session.hpp"
#include "producers.hpp"
#include "hud_link.hpp"
#include "render.hpp"
#include "most_hud.hpp"
#include "cluster/video/native/screen_output.hpp"
#include "cluster/video/native/control.hpp"
#include "cluster/video/supervisor.hpp"
#include "cluster/video_settings.hpp"
#include <signal.h>
#include <string.h>
#include <stdlib.h>

namespace {
typedef kombi::pip::screen::ScreenOutput Output;
static uint8_t pixels[sport::Width * sport::Height * 4];
// Manager captures stdout in the app log available from the paired phone.
void trace(const char* phase, int detail = 0) {
    printf("HUD_EVENT t=%u step=%s value=%d\n", sport::now(), phase, detail);
    fflush(stdout);
}
static_assert(VideoProfile::HudWidth == 277 && VideoProfile::HudHeight == 160 &&
                  VideoProfile::HudSelection == 0,
              "Review supported HUD size before changing profiles");
static_assert(sport::Width == int(VideoProfile::ContentWidth) &&
                  sport::Height == int(VideoProfile::ContentHeight) &&
                  sport::Left == int(VideoProfile::PaddingX) &&
                  sport::Active == int(VideoProfile::FittedWidth),
              "HUD renderer and G30 producer must use the same input geometry");

sport::ProducerWatch producers = {};
bool navigationVisible() {
    return producers.poll(true) != sport::Clear;
}

int run(Control& control, Output& output, sport::Channel& channel) {
    int result =
        sport::startHud(control, output, channel, VideoProfile::ScreenContextFlags, navigationVisible);
    if (result || channel.selfTest) return result;
    output.metadata_profile = VideoProfile::MetadataHudMap;

    sport::Frame last = sport::emptyFrame(sport::diesel());
    uint32_t lastPosted = 0, lastSample = sport::now(), lastProgress = lastSample;
    while (!interrupted && !channel.stopRequested && !channel.intervention) {
        if (!control.pump()) {
            if (control.selected_sink == Control::UnsupportedSink) return sport::UnsupportedSink;
            return interrupted ? 0 : sport::LinkFailed;
        }
        if (control.selected_sink != Control::HudSink) return sport::SelectHud;
        uint32_t t = sport::now();
        sport::Frame f;
        if (channel.read(f, t)) {
            lastSample = t;
            if (!output.posts || !sport::same(last, f) || t - lastPosted >= 1000) {
                sport::draw(pixels, f);
                if (interrupted || channel.stopRequested || channel.intervention) break;
                if (!output.present(pixels, (0x5678u + output.posts) & 65535, false))
                    return sport::PostFailed;
                if (!channel.posted) {
                    channel.posted = 1;
                    trace("first_frame");
                }
                if (t - lastProgress >= 30000) {
                    trace("posts", int(output.posts));
                    lastProgress = t;
                }
                last = f;
                lastPosted = t;
            }
        } else if (t - lastSample > 250) {
            // Publisher heartbeat expired or stopped. Release the HUD.
            return 22;
        }
        usleep(25000);
    }
    return 0;
}
int service() {
    const char* path = getenv("SPORTHUD_CHANNEL");
    int fd = sport::channelName(path) ? shm_open(path, O_RDWR, 0) : -1;
    sport::Channel* channel = sport::mapChannel(fd);
    if (fd >= 0) close(fd);
    if (!channel) return 22;
    setvbuf(stdout, 0, _IOLBF, 0);
    service_mode = true;
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, SIG_IGN);
    Control control = {};
    control.control = control.udp = control.guidance = -1;
    control.rpc_session = 1;
    control.diagnostic_port = &channel->guidancePort;
    Output output = {};
    int marker = open(aa_cluster::ActiveMarker, O_WRONLY | O_CREAT | O_EXCL, 0600);
    int rc = 21;
    if (marker >= 0) {
        char owner[24];
        int length = snprintf(owner, sizeof(owner), "%ld\n", long(getpid()));
        bool marked = write(marker, owner, length) == length;
        close(marker);
        rc = marked ? run(control, output, *channel) : 1;
        sport::barrier();
        unsigned reason = channel->intervention;
        // A takeover can coincide with a transport failure or Stop, before
        // the controller has published its next observation.
        sport::Intervention external = producers.poll(true);
        if (sport::relinquishOnly(external)) reason = external;
        if (reason) trace("yield", reason);
        if (channel->stopRequested || interrupted) {
            trace("stop_observed", channel->gear);
            if (rc == 1 || rc == 22 || rc == 23) rc = 0;
        }
        // The windshield can retain the most recent picture while Guidance
        // is cancelling. Clear our own active HUD frame before that handshake.
        bool displaced =
            sport::relinquishOnly(reason) || rc == sport::SelectHud || rc == sport::UnsupportedSink;
        if (output.posts && control.selected_sink == Control::HudSink && !displaced && rc == 0) {
            memset(pixels, 0, sizeof(pixels));
            bool blank = output.present(pixels, (0x5678u + output.posts) & 65535, false);
            trace("blank_posted", int(blank));
        }
        // The OEM route may now own the same Guidance handle. Never send
        // it our cancellation graph, including on an interrupted create RPC.
        if (displaced || sport::relinquishOnly(channel->intervention)) {
            trace("detach_only", reason);
            if (control.guidance >= 0) close(control.guidance);
            control.guidance = -1;
            control.handle = 0;
            control.pending_reply = false;
        }
        bool clean = control.close();
        trace("guidance_closed", int(clean));
        clean = output.close() && clean;
        trace("display_cleanup_ok", int(clean));
        if (!clean || unlink(aa_cluster::ActiveMarker)) rc = 3;
    }
    munmap(channel, sizeof(*channel));
    printf("SPORT_HUD_END status=%d posts=%u\n", rc, output.posts);
    return rc;
}
} // namespace
int main(int argc, char** argv) {
    if (argc == 4 && (!strcmp(argv[1], "--supervise") || !strcmp(argv[1], "--most") ||
                      !strcmp(argv[1], "--6wa-f11") || !strcmp(argv[1], "--auto") ||
                      !strcmp(argv[1], "--6wb-nbt") || !strcmp(argv[1], "--6wb-classic"))) {
        if (!sport::channelName(argv[3]) || setenv("SPORTHUD_CHANNEL", argv[3], 1)) return 22;
        int fd = shm_open(argv[3], O_RDWR, 0);
        sport::Channel* channel = sport::mapChannel(fd);
        if (fd >= 0) close(fd);
        if (!channel) return 22;
        int rc = 130;
        if (strcmp(argv[1], "--supervise")) {
            setvbuf(stdout, 0, _IOLBF, 0);
            signal(SIGTERM, on_signal);
            signal(SIGINT, on_signal);
            signal(SIGHUP, on_signal);
            signal(SIGPIPE, SIG_IGN);
            sport::mosthud::Link link = {};
            link.output = !strcmp(argv[1], "--6wa-f11")       ? sport::F11Wa
                          : !strcmp(argv[1], "--auto")        ? sport::Auto
                          : !strcmp(argv[1], "--6wb-nbt")     ? sport::WbNbt
                          : !strcmp(argv[1], "--6wb-classic") ? sport::WbClassic
                                                              : sport::F30Wa;
            link.fd = 3;
            link.parent = atoi(argv[2]);
            link.channel = channel;
            link.interrupted = &interrupted;
            if (!channel->stopRequested && link.parent > 1) rc = link.execute(pixels);
        } else {
            trace("supervisor_started", channel->selfTest);
            if (!channel->stopRequested) rc = aa_cluster::supervise_player(argv[0], argv[2]);
        }
        trace("supervisor_exit", rc);
        channel->resultPlusOne = unsigned(rc + 1);
        sport::barrier();
        munmap(channel, sizeof(*channel));
        shm_unlink(argv[3]);
        return rc;
    }
    if (argc == 2 && !strcmp(argv[1], "--service")) return service();
    if (argc == 2 && !strcmp(argv[1], "--inspect")) {
        Output o = {};
        bool ok = o.inspect();
        return o.close() && ok ? 0 : 1;
    }
    // The supervisor calls this after reaping its child. This app has no
    // hardware decoder or asynchronous renderer provider to drain.
    if (argc == 3 && !strcmp(argv[1], "--cleanup-renderer")) return 0;
    return 2;
}
