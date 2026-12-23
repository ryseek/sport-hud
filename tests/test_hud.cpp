// Exercise the exact handshake policy with a fake display and Guidance service.
// No QNX SDK headers or car network access required.
#include "hud_link.hpp"
#include <assert.h>
#include <string.h>

namespace {
struct Link {
    enum Sink { UnknownSink, ClusterSink, HudSink, UnsupportedSink };
    Sink selected_sink;
    bool ack, guidanceOk, connected, guidance;
    bool connect_sink() {
        connected = true;
        return ack;
    }
    bool start_guidance() {
        guidance = true;
        return guidanceOk;
    }
};
struct Screen {
    bool compatible, canCreate, inspected, created;
    bool inspect(int flags) {
        inspected = true;
        return flags == 1 && compatible;
    }
    bool create() {
        created = true;
        return canCreate;
    }
};
struct Channel {
    bool selfTest, stopRequested, intervention, linkVerified;
};
struct Case {
    Link link;
    Screen output;
    Channel channel;
    bool busy;
    explicit Case(bool test)
        : link{Link::HudSink, true, true, false, false}, output{true, true, false, false},
          channel{test, false, false, false}, busy(false) {}
    void check(int expected) {
        int rc = sport::startHud(link, output, channel, 1, [this] { return busy; });
        assert(rc == expected);
        assert(channel.linkVerified == (!rc || output.created));
        if (channel.selfTest || (rc && rc != sport::GuidanceFailed)) assert(!link.guidance);
        if (channel.selfTest) assert(!output.created);
    }
};
void testMode(bool test) {
    Case good(test);
    good.check(0);
    assert(good.link.connected && good.output.inspected);
    assert(good.output.created == !test && good.link.guidance == !test);

    Case cluster(test);
    cluster.link.selected_sink = Link::ClusterSink;
    cluster.check(sport::SelectHud);
    assert(!cluster.output.inspected);
    Case unsupported(test);
    unsupported.link.selected_sink = Link::UnsupportedSink;
    unsupported.link.ack = false;
    unsupported.check(sport::UnsupportedSink);
    assert(!unsupported.output.inspected);
    Case disconnected(test);
    disconnected.link.ack = false;
    disconnected.check(sport::LinkFailed);
    Case unknown(test);
    unknown.link.selected_sink = Link::UnknownSink;
    unknown.check(sport::LinkFailed);
    Case conflict(test);
    conflict.busy = true;
    conflict.check(sport::Busy);
    Case stopped(test);
    stopped.channel.stopRequested = true;
    stopped.check(sport::Cancelled);
    assert(!stopped.link.connected);
    Case yield(test);
    yield.channel.intervention = true;
    yield.check(sport::Cancelled);
    assert(!yield.link.connected);
    Case wrongScreen(test);
    wrongScreen.output.compatible = false;
    wrongScreen.check(sport::ScreenFailed);
    assert(!wrongScreen.output.created);
}
} // namespace

int main() {
    testMode(true);
    testMode(false);
    Case racing(false);
    unsigned observations = 0;
    int late =
        sport::startHud(racing.link, racing.output, racing.channel, 1, [&] { return ++observations == 2; });
    assert(late == sport::Busy && racing.output.created && !racing.link.guidance);
    Case noWindow(false);
    noWindow.output.canCreate = false;
    noWindow.check(sport::ScreenFailed);
    Case guidance(false);
    guidance.link.guidanceOk = false;
    guidance.check(sport::GuidanceFailed);
    for (int code = -1; code <= 130; ++code) assert(strlen(sport::resultLabel(code)) <= 24);
    puts("PASS 21 HUD startup cases, including no guidance or window during self-test");
}
