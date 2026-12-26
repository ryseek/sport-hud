#pragma once

namespace sport {
// Codes 90..98 are the pinned display supervisor's stable exit statuses.
// A probe never opens a window or starts Guidance. Success is reported
// only after the handshake AND the supervisor's teardown have completed.
enum HudResult {
    LinkFailed = 1,
    CleanupFailed = 3,
    SelectHud = 20,
    Busy = 21,
    StaleChannel = 22,
    Cancelled = 23,
    UnsupportedSink = 24,
    ScreenFailed = 25,
    GuidanceFailed = 26,
    PostFailed = 27,
    TimedOut = 28,
    TestInterrupted = 29,
    NotParked = 30,
    NoMost = 31,
    NoTerminal = 32,
    NoSize = 33,
    MostRejected = 34,
    MostStale = 35,
    MostBusy = 36,
    MostLost = 37,
    MostHidden = 38,
    ChooseTransport = 39,
    SizeRefused = 40,
    NoSurface = 41,
    WaUnverified = 42,
    ClusterRoute = 43,
    RouteUnclear = 44,
};

inline const char* resultLabel(int rc) {
    switch (rc) {
    case ClusterRoute:
        return "Enable HUD navigation";
    case RouteUnclear:
        return "Check HUD routing";
    case WaUnverified:
        return "6WA 120x72 unverified";
    case NoSurface:
        return "HUD surface absent";
    case SizeRefused:
        return "Size request refused";
    case ChooseTransport:
        return "Ambiguous HUD layout";
    case NoMost:
        return "MOST unavailable";
    case NoTerminal:
        return "No MOST HUD terminal";
    case NoSize:
        return "No HUD size reply";
    case MostRejected:
        return "MOST request rejected";
    case MostStale:
        return "MOST reply timeout";
    case MostBusy:
        return "MOST display in use";
    case MostLost:
        return "MOST link lost";
    case MostHidden:
        return "Check HUD cleared";
    case LinkFailed:
        return "HUD link failed";
    case SelectHud:
        return "Select HUD navigation";
    case Busy:
    case 91:
        return "HUD busy";
    case StaleChannel:
        return "HUD data expired";
    case UnsupportedSink:
        return "HUD format unsupported";
    case ScreenFailed:
    case 94:
        return "Screen check failed";
    case GuidanceFailed:
        return "Guidance link failed";
    case PostFailed:
        return "HUD frame failed";
    case TimedOut:
        return "HUD check timed out";
    case Cancelled:
    case TestInterrupted:
    case 130:
        return "HUD check interrupted";
    case NotParked:
        return "Test requires Park";
    case 90:
        return "Check NBT Evo setup";
    case 92:
    case 93:
        return "HUD address unavailable";
    case 95:
        return "HUD startup failed";
    case CleanupFailed:
    case 96:
        return "HUD cleanup failed";
    case 97:
        return "Display in use";
    case 98:
        return "No display manager";
    default:
        return "HUD unavailable";
    }
}

inline bool cleanupFailed(int rc) {
    return rc == CleanupFailed || rc == 96;
}
} // namespace sport
