#pragma once
#include "diagnostics.hpp"
#include <stdio.h>

namespace sport {
// Control validates the exact protocol, destination and geometry using the
// pinned profile. Even a recognized instrument cluster is not a HUD.
template <class Control> int connectHud(Control& control) {
    if (!control.connect_sink())
        return control.selected_sink == Control::UnsupportedSink ? UnsupportedSink : LinkFailed;
    if (control.selected_sink == Control::ClusterSink) return SelectHud;
    if (control.selected_sink != Control::HudSink) return LinkFailed;
    return 0;
}

// Both modes use the same path up to the link check. Separated from the
// rendering loop so a successful self-test cannot fall through to drawing.
template <class Control, class Output, class Channel, class Occupied>
int startHud(Control& control, Output& output, Channel& channel, int contextFlags, Occupied busy) {
    if (channel.intervention || channel.stopRequested) return Cancelled;
    puts("HUD_CHECK preflight=ok step=display-link");
    int rc = connectHud(control);
    if (rc) return rc;
    if (busy()) return Busy;
    if (channel.intervention || channel.stopRequested) return Cancelled;
    if (!output.inspect(contextFlags)) return ScreenFailed;
    if (channel.intervention || channel.stopRequested) return Cancelled;
    puts("HUD_CHECK screen=ok destination=hud size=277x160");
    channel.linkVerified = 1;
    if (channel.selfTest) return 0;
    if (!output.create()) return ScreenFailed;
    // Screen setup can outlast a poll interval. Check again immediately
    // before the first transaction that could replace another client's graph.
    if (channel.intervention || channel.stopRequested) return Cancelled;
    if (busy()) return Busy;
    if (!control.start_guidance()) return GuidanceFailed;
    return 0;
}
} // namespace sport
