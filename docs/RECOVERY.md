# Diagnosing a blank Sport HUD

Since 1.1.2, video mode uses the optional NBT Manager Tap channel for passive
Guidance monitoring. Earlier releases do not use that channel. For F-series MOST transports see [6WA and 6WB diagnostics](F30.md).

## Choosing the transport

Since 1.1.4, Auto listens through stock Manager for live SOME/IP service
discovery messages on UDP 30490 during startup. The [offer parser](../src/display_offer.hpp)
requires KOMBI's B009 DisplaySink service, instance 1, major version 1,
a positive lifetime and its referenced TCP endpoint. Offers expire after at
most three seconds. A withdrawal cancels pending evidence. Once selected,
a running session keeps its transport. Missing later advertisements never
interrupt a running display.

`HUD_AUTO selected=video evidence=B009` means the video path was chosen.
The next `SINK` reports the actual destination. Only 277 × 160 with
selection 0 permits HUD video. A 620 × 313 cluster reply (selection 1)
leads to code 20 even when discovery worked. The retry checks the
destination again without forcing a routing change.

Without an offer the app can check the MOST registry and sizes once the
[F-series startup checks](F30.md#startup-and-recovery) pass.
A late video offer can resolve an empty registry after its timeout. The
app never switches away from a live renderer or a refused size query.
If neither transport is identified, stop and choose the correct manual
profile. Manager preserves that choice until changed.

For a 6WA display, [observe mode](F30.md#observe-bmw-navigation) records
the factory buffer numbers, visibility and routing events without sending
display commands. A `52/00 CFF` message and a B009 offer belong to
different display protocols. The 6WA route check does not change the
G30 code 20 retry policy.

## Camera and parking checks

Since sequence 12, Sport HUD also checks the optional `hmi.graphicalContext` record. A
recognized camera view blocks both transports. If a camera was detected,
a missing or malformed record cannot dismiss it. The controller keeps
the camera flag and omits screen text from its logs. Some Manager builds
or screens may provide no usable record. Close the camera before testing.

The retry rules below apply to video. F-series transport has separate
[parked checks and recovery limits](F30.md#startup-and-recovery).

## Temperature gaps

Warm-up keeps the last valid value for each temperature for up to 30 seconds.
Oil and engine readings expire independently. Repeated polls of the same
record, a missing field or an unavailable value do not renew its timer.
A new valid sample replaces the value even if the temperature has not changed.
The cache lives only in the running controller. After expiry the renderer
shows dashes until the next valid sample. The cache never affects gear,
RPM, parking, navigation or HUD ownership.

## What to capture

Keep the car parked. Save one continuous log from before the interruption through at
least 30 seconds after it ends, before manually restarting. For a cold start, allow
for the retry delays below. Note when the engine started, when the windshield changed,
and what App Manager showed. For navigation, include the name and version of any
CarPlay HUD add-on. Remove addresses, VINs and other personal data before sharing.

- In Manager, open **Apps → Sport HUD → Show log**. Keep the first `HUD_CHECK`,
  `SINK`, `REFUSE`, `HUD_STATE`, `HUD_EVENT`, `HUD_RECOVERY` and shutdown messages.
- If an image stays frozen or anything looks wrong, stop the app. A successful
  Screen post cannot establish what the driver sees.

## Reading the timeline

`HUD_STATE` records state changes and a sample every 30 seconds. Times are monotonic
milliseconds. `block` is the effective reason for waiting. `external` is the separate
producer observation, so overlapping interruptions remain distinguishable.
A missing signal is -32768. `guidance_age_ms` is time since the last observed update
(zero when missing). Manager can deliver guidance only on changes, so even a long
silence cannot establish that a route ended.

| Code | Observation |
| --- | --- |
| 0 | No known interruption |
| 1 | Factory guidance or a CarPlay add-on reporting that BMW took over |
| 2 | Reverse, parking sensors or a recognized camera view |
| 3 | Another display marker or lock |
| 4 | Connected Android Auto with an enabled map profile |
| 5 | Compatible CarPlay HUD add-on reporting guidance |
| 6 | Uncertain owner, missing guidance or incomplete producer state |
| 7 | Required gear or parking data unavailable |

`posted=1` means the current renderer posted at least once. Look for an increasing
`HUD_EVENT step=posts` count to check continued progress. If posts advance while the
HUD is blank with `block=0`, another client may have replaced the shared Guidance
graph. Record the competing service if possible. Repeatedly creating that graph
could erase a real route.

## What recovery does

With automatic resume enabled, the video renderer waits for all observed interruptions to
clear and the old worker to exit. There is a settling time of at least 1.8 seconds
from the last clear, subject to polling and retry delays. A known takeover tells
the renderer to release its own resources without blanking or cancelling the
successor's Guidance handle. A normal Stop still clears Sport HUD's own output.

| Observation | Response |
| --- | --- |
| Cluster offered instead of the HUD (code 20) | Retry after 2, 4, 8, 16 and 30 seconds. While code 20 persists, keep checking every 30 seconds when the other checks are clear. Look for `HUD_RECOVERY` with `code=20 wait=hud delay_ms=30000`. |
| Missing display manager, busy window, transient link or Screen failure | Retry after 2, 4, 8, 16 and 30 seconds. Each attempt repeats the full display and lease checks. |
| Engine off in Park, then RPM at or above 450 for a second | Once per session, rearm exhausted or pending retries and let the display settle. A working renderer stays up. |
| Stale gear or parking signal | Wait for valid readings. A running self-test still aborts. |
| Active guidance that never clears | Stay paused. A timer or an RPM change cannot authorize taking the display. |
| Unsupported geometry, address conflict, uncertain cleanup or unrecognized exit | Stop. Inspect the error before restarting. |
| Automatic resume disabled or self-test selected | No automatic retry. |

The optional [CarPlay HUD activity signal](https://github.com/ftojke/BMW-iDrive6-CarPlay-HUD/blob/main/src/hg_ipc.h)
is a read-only observation of the v1 header and sequence trailer. Sport HUD skips
road names and maneuver data. A missing file on an unmodified system is normal.
After observing an active producer, the app waits for an explicit idle report.
A stopped producer that leaves stale state can therefore keep Sport HUD paused.
Other add-ons may be invisible to this check.

## Passive Guidance monitoring

The signed package requests the optional [stock Manager Tap](https://github.com/NBTFoundry/manager/blob/v0.48.0/docs/tap-bridge.md)
on bridge 1.21 or later. Approving the additional **MOST bus** read permission
allows copies of traffic to TCP 30502 and UDP 30490 on vlan73. The 0.12.0 phone file
preview can omit this permission. Review the car's approval screen.

With the car parked, start Sport HUD, start one route and cancel it explicitly.
Note when the arrow appears and disappears. Save the log 30 seconds after
cancelling. If the add-on hides an arrow while the route remains active, record
that time separately. Include the HUD add-on name if known.

| HUD_B006 field or event | Interpretation |
| --- | --- |
| `enabled=1` | Manager reports that it can supply the requested traffic. |
| `enabled=0` or `unavailable` | No observation is possible. The existing display policy still runs. |
| `own` and `external` | Cumulative Guidance request counts, separated using the renderer's bound address and TCP port. |
| `would_yield` | Another flow began modifying Guidance. The numeric value is the first method observed. |
| `picture_detached` | A detailed maneuver no longer references a picture. Guidance may continue. |
| `cancel_candidate` | The observed flow sent states 7, 5 and 0, an empty list, initialization and a destination update on the same handle. |
| `would_resume` | A candidate was followed by at least 1.8 seconds of quiet with the other checks clear. |
| `hold`, `incomplete` or `uncertain=1` | Conditions were unsuitable or the monitor lost track of the stream. |

The TCP Guidance events are diagnostic predictions only. They never
start a renderer or change the recovery state. The original BMW, parking and producer guards still
apply. Another client may clear the display without ending a route or use
a different cancellation sequence. The destination port filter omits replies,
so even a complete sequence cannot prove a successful release.

The monitor keeps at most eight stream cursors, filters for the KOMBI
endpoint and service 0xB006, and processes bounded batches. It logs events
and counts without route text, packet dumps, process IDs or addresses.
A gap invalidates the current cancellation sequence. Manager can drop copies
under load. A quiet stream alone never produces a release prediction.

## Optional QNX observation

With an existing authorized shell on the parked head unit, run the source-only
[observer](../tools/observe-hud.sh) during one cycle. The default is 60 samples,
with a one-second pause between samples. A count from 1 to 180 is accepted.
It runs separately from Sport HUD and needs the QNX shell tools and permission
to read the Screen descriptors. It is never packaged.

```sh
sh observe-hud.sh 60
```

The observer filters numeric [sockstat](https://www.qnx.com/developers/docs/6.5.0SP1.update/com.qnx.doc.neutrino_utilities/s/sockstat.html)
output to connected TCP clients of the cluster's Guidance and DisplaySink services.
It also follows the text descriptors of windows listed on Screen display 2. Compare
PIDs before, during and after the interruption. A service can share a process with
another component, keep a socket open while idle, or send an arrow without creating
a Screen window. Brief connections can fall between samples. No single row proves
ownership of the remote graph. The observer never terminates a process, removes
a marker, captures pixels or reads packet payloads.
