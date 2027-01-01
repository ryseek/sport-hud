# Why a 6WA bitmap can survive Stop in NBT Manager

**Manager stops reading application MOST requests before it asks the application to exit.** On this path, Sport HUD 1.1.9 can write its final display commands to the local socket and still leave a bitmap in the cluster. A subsequent vector session updates different buffers. The cluster can then combine a new gauge with the old Classic arc.

We reproduced the unread requests in Manager’s stock shutdown routine and the retained bitmap in a separate F30 6WA firmware simulation. The owner’s log matches this sequence. The log does not identify their Manager version or capture traffic at the cluster. The [partial bitmap shapes](https://github.com/ryseek/sport-hud/issues/2#issuecomment-8261664471) during a running session need a separate explanation.

## Evidence from the car

The [overlap photos](https://github.com/ryseek/sport-hud/issues/2#issuecomment-8261745347) show parts of Classic behind other layouts. The [attached app log](https://github.com/ryseek/sport-hud/issues/2#issuecomment-8261917900) records four complete runs of 1.1.9 on 31 December 2026. Times below come from the log. The second timestamp marks the Manager’s completion message. It does not record when the driver pressed Stop.

| Start | Stopped | Mode | Last layout | Swap replies | Cleanup waits in milliseconds, by handle |
| --- | --- | --- | --- | ---: | --- |
| 17:49:30 | 17:50:12 | Bitmap | Classic | 131 | 16 → 254, 1 → 252, 5 → 252, 6 → 252 |
| 17:50:22 | 17:50:54 | Vector | Classic | 28 | 1 → 255, 5 → 252, 6 → 252 |
| 17:51:01 | 17:51:35 | Vector | Classic | 28 | 1 → 252, 5 → 252, 6 → 253 |
| 17:51:55 | 17:52:26 | Bitmap | Classic | 77 | 16 → 250, 1 → 252, 5 → 252, 6 → 252 |

All four runs measured 126 × 77 on buffers 5 and 6. Both bitmap runs also measured 250 × 116 on frame 16. The renderer counted 264 swap replies while running. At shutdown **all 14 cleanup calls** recorded `host_ok=0` and code 35. Each run ended with `result=38 verified=1 posted=1 displaced=0`.

- [Code 35](https://github.com/ryseek/sport-hud/blob/v1.1.9/src/diagnostics.hpp#L21-L28) means the renderer timed out. [Code 38](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/most_hud.hpp#L851-L859) means cleanup failed. Neither code identifies the state of a physical display.
- The [250 ms cleanup deadline](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/most_hud.hpp#L310-L340) belongs to Sport HUD. For visibility and erase operations the app waits for a matching Manager `RESULT`. It waits for a terminal reply only on size queries and image uploads. Consequently `terminal_ok=0` on a hide or erase supplies no evidence of a cluster refusal.
- `displaced=0` means Sport HUD did not detect a takeover. It cannot establish exclusive ownership.

## Where the requests stop

We checked the upstream NBTFoundry Manager sources on 31 December 2026. The latest tag was [v0.60.6](https://github.com/NBTFoundry/manager/releases/tag/v0.60.6), a prerelease. Its commit matched [main at 8bb8696](https://github.com/NBTFoundry/manager/commit/8bb8696bb7091321833f838ab0c44be06bc669d2). The latest stable release was [v0.59.1](https://github.com/NBTFoundry/manager/releases/tag/v0.59.1).

| Manager revision | Evidence | Relevant source |
| --- | --- | --- |
| [v0.48.0](https://github.com/NBTFoundry/manager/commit/7dfa4c8e9fca2f3275bf7f27f15bab9d4e3cbc34) | Host experiment and source review | [Normal loop](https://github.com/NBTFoundry/manager/blob/v0.48.0/src/process/app_host_run.cpp#L88-L109) · [Shutdown](https://github.com/NBTFoundry/manager/blob/v0.48.0/src/process/app_host_run.cpp#L184-L215) |
| [v0.59.1](https://github.com/NBTFoundry/manager/commit/3a1cd30df8ec0a03afe2a099e71ac7a0c2e5ee8e) | Source review | [Normal loop](https://github.com/NBTFoundry/manager/blob/v0.59.1/src/process/app_host_run.cpp#L89-L110) · [Shutdown](https://github.com/NBTFoundry/manager/blob/v0.59.1/src/process/app_host_run.cpp#L190-L218) |
| v0.60.6 and main | Source review | [Normal loop](https://github.com/NBTFoundry/manager/blob/8bb8696bb7091321833f838ab0c44be06bc669d2/src/process/app_host_run.cpp#L89-L110) · [Shutdown](https://github.com/NBTFoundry/manager/blob/8bb8696bb7091321833f838ab0c44be06bc669d2/src/process/app_host_run.cpp#L190-L218) |

The order is the same in all three revisions. The files implementing `AppOutput::stopChild`, process group termination, the MOST service and its C API were byte-identical across those revisions.

1. The [worker signals the app host](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/worker/worker.cpp#L136-L149). The [host records the stop request](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/host_signals.cpp#L15-L17), [leaves its supervision loop](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/app_host_run.cpp#L145-L148) and [enters shutdown](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/app_host.cpp#L60-L80).
2. During normal operation [HostChannels::poll](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/host_channels.cpp#L143-L149) calls the MOST service. [MostService::poll](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/most/service.cpp#L237-L280) reads each application datagram, checks the request, forwards accepted messages through DSI and sends a result with the request ID. The [DSI callback handles incoming messages](https://github.com/NBTFoundry/manager/blob/v0.60.6/include/nbt/most_service.h#L5-L9). It cannot replace this outgoing request loop.
3. During shutdown [AppOutput::stopChild](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/app_output.cpp#L65-L98) calls [terminate](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/process_group_stop.cpp#L43-L84), which sends `SIGTERM` to the [app process group when available](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/process/process_group.cpp#L29-L35). The host then drains the log pipe, checks for child exit and waits up to 20 ms per iteration. It never services MOST during this wait.
4. The channel remains open until the child exits. This permits writes to queue. The subsequent [MOST shutdown](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/most/service_api.cpp#L94-L118) clears [notification subscriptions](https://github.com/NBTFoundry/manager/blob/v0.60.6/include/nbt/most/service.hpp#L24-L27). It does not forward the queued application commands.

## Why the next gauge can overlap

On terminal `82/00`, Sport HUD uses [picture 19 on frame 16](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/most_hud.hpp#L656-L689) for the bitmap. The [Classic background](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/wa_bitmap.hpp#L255-L267) contains the entire arc. A separate foreground masks the unlit segments and draws the gear.

The [normal cleanup sequence](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/most_hud.hpp#L524-L546) uses `0x204` to hide 16, 19 and 1, then `0x220` to erase touched polygon buffers 5 and 6. If hiding 16 times out, the code skips 19 and continues with the remaining cleanup. That explains the four bitmap calls in the log. Vector mode sends the last three calls only.

Each launch creates a [fresh renderer](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/player.cpp#L158-L172). Its [vector path](https://github.com/ryseek/sport-hud/blob/v1.1.9/renderer/most_hud.hpp#L631-L665) replaces the foreground using buffers 5 and 6 on parent 1. It has no proof that an existing picture on 19 belongs to this app. Blindly clearing it could disrupt BMW guidance or another producer.

Longer timeouts and retries cannot make a stopped host loop read the socket. An app can release its own verified layers while the bridge is still responsive. Manager controls when a user-initiated Stop begins, so the app alone cannot guarantee that opportunity.

## Reproduction and controls

### Local host test

On macOS we compiled the unmodified v0.48.0 `AppOutput::stopChild`, process termination code, MOST socket constructor and wire codec. A cooperative fixture child substituted for the application. This experiment used local Unix datagrams only. It required no car, QNX, DSI server or firmware.

1. Create a pair with `nbt_most_service_socket` and a log pipe with `AppOutput::open`. Start the child in its own process group. Wait for its readiness signal after it installs a `SIGTERM` handler.
2. On signal, let the child’s normal loop send the four bitmap or three vector requests from the table, one at a time. Give each a distinct request ID and wait up to 250 ms for its matching `RESULT`. Use the observed four-call sequence in both test arms to hold the workload fixed.
3. In the stock case, call `stopChild`. After reaping the child, drain the host socket and decode the queued request IDs, methods and handles.
4. In the control, use the same termination primitive and service the socket while waiting. A fixture reads each request and returns a matching synthetic `SENT` result. Repeat each case three times.

| Host path | Bitmap results | Vector results | Unread after exit | Elapsed per launch |
| --- | ---: | ---: | ---: | --- |
| Stock stop routine | 0/12 | 0/9 | 21/21 | 1,006–1,009 ms bitmap, 753–756 ms vector |
| Active control | 12/12 | 9/9 | 0/21 | 1–2 ms |

Every individual stock wait lasted 250–252 ms. Reading the actual requests back from the host queue distinguishes failure to consume them from loss of the reply. The active control measures only local servicing. A real [`SENT` result](https://github.com/NBTFoundry/manager/blob/v0.60.6/docs/most-bridge.md#L253-L268) confirms handoff to the MOST server. It cannot certify the final image.

### F30 6WA firmware replay

A separate test used the ARM controller and renderer extracted from the [signed 1.1.9 release](https://github.com/ryseek/sport-hud/releases/tag/v1.1.9) with HMIEmu. We simulated QNX services, Manager, Park at zero speed, windshield routing and size replies. Within each run we kept the cluster alive across four launches in the owner’s order, bitmap → vector → vector → bitmap. Each ended in Classic. We changed how the fixture handled shutdown requests.

| Stop traffic | Launches | Renderer result | Original HUD restored after Stop |
| --- | ---: | --- | ---: |
| Forward commands and return results | 4 | 23 (normal cancellation) | 4/4 |
| Forward commands, withhold results | 4 | 38 | 4/4 |
| Withhold both commands and results | 8 across two runs | 38 | 0/8 |

In the last condition the 126 × 77 background bytes matched the previous Classic bitmap in **28 of 28 sampled vector frames**. HMIEmu’s normal composition masked that background. The retained layer is reproducible. Its exact visibility through the foreground on the owner’s projector remains unverified. A timeout alone cannot tell which of the last two conditions occurred on a car.

## Sport HUD 1.1.10 mitigation and limits

**Sequence 23 can release the HUD while Manager still services MOST.** While
parked, leave Sport HUD running in display mode. Choose **OPTION → Start
mode → clear**, wait for **HUD released** and check that the gauge has
disappeared before pressing Stop. The setting persists. A cold launch in
**clear** sends no display commands and cannot remove a previous session’s
image. Select **display** again before launching the gauges.

On the manual `f30-6wa` profile, changing **F30 6WA rendering** or **6WA fit**
while running also requests a release. The [controller](../src/main.cpp)
keeps the app alive, waits for its renderer to finish and reports the result.
Wait for release, then stop and restart to apply the change. **HUD handed off**
indicates that the app yielded. **Check HUD cleared** indicates a cleanup
failure. Neither message confirms a blank windshield.

The [renderer](../renderer/most_hud.hpp) attempts to hide its own picture 19
even after a timeout hiding frame 16, provided it still has the same display
and has observed no takeover. It preserves the failure status. A vector
session never hides a previous session’s bitmap.

### How the two fits handle the layers

The [hybrid renderer](../renderer/wa_bitmap.hpp) uploads a separate RGB555
background for each layout to picture 19. It draws live readings, gear and
masks in alternating 126 × 77 icons 5 and 6. A size reply cannot determine
the relative position of the layers or which foreground colour is transparent.

| 6WA fit | Assumed layer alignment | Foreground transparency |
| --- | --- | --- |
| `glass` (default) | The photo model shifts the bitmap 6 pixels left and 5 up. The app compensates by uploading at (98, 27). | Cleared pixels (`0x8001`) reveal the background. Ink 9 (`0x8000`) covers it with black. |
| `native` | HMIEmu uses zero relative shift. The app uploads at (92, 22). | Ink 9 reveals the background. A cleared pixel covers it. |

When starting a [vector gauge](../renderer/wa_126.hpp) with `glass`, the
app paints a black rectangle inside its own icon before drawing each gauge.
It can cover a retained image within that rectangle, even if the previous
Stop failed. The `native` fit relies on the opaque cleared icon instead.
Neither fit deletes the underlying picture. A different offset or artwork
extending outside the covered area can still leave visible pixels.

### Verification on sequence 23

We kept one CT-M-01 simulator running through each four-launch sequence
(hybrid → vector → vector → hybrid, ending each launch in Classic).
We recorded the raw layers as well as the emulator’s final image.

| Test | Result |
| --- | --- |
| Withhold all Stop traffic after the signal on all four launches | 0/4 immediate restores. All four reported cleanup failure (38). |
| Inspect both vector restarts after interrupted Stops | The same Classic background remained behind all 14 sampled vector frames. Under the `glass` model it contributed **zero visible pixels** in every sample, including the second restart. |
| Change rendering twice and use live **clear** twice while the bridge is active | 4/4 releases reported **HUD released** and restored the factory image. |
| Withhold live release replies in the ARM fixture | Both hybrid and vector reported **Check HUD cleared** (38). |

The vector restart check covered all nine combinations of 5–7 pixels left
and 4–6 pixels up, including the estimated (−6, −5) shift. We also checked
19 hybrid samples per fit across all six layouts. The native graphics copy
agreed with the recorded layers in all 90 frames (52 across the two
four-launch sequences and 38 hybrid samples). The `glass` result comes
from recomposing the captured layers under the photo assumptions.
Physical alignment and transparency still need an in-car check.

The bench simulated vehicle data, QNX services, routing, Manager and size
replies. **Direct Stop can still leave the last gauge visible.** The vector
mask only takes effect when the next gauge draws.

### Sequence 25

#### Layer transitions and cleanup

The bitmap uses a single known picture slot. To change it safely, Sport
HUD posts a full black rectangle in the spare 126 × 77 icon and swaps
that icon into view. The fill is 9 on the glass fit and 1 on native.
The selected fit must match the cluster's transparency rule. The
renderer withdraws and reloads the artwork behind the cover, stages the
matching live data, then swaps the completed gauge into view. The other
foreground buffer and the bitmap are never treated as a single atomic
write. The only visible change at the end is one icon swap.

The renderer rechecks a coherent snapshot of the requested layout,
accent, scale, red band, brightness, palette and gear after pacing, before
the foreground swap. The controller reads the completed layout from the
shared channel. It can say **Updating HUD** while the app holds the
cover. A long-running session keeps its first-frame flag through a layout
change so a subsequent update cannot trigger the startup deadline.

Live Clear waits for an outstanding swap result before choosing the spare
buffer. On the active Hybrid display it uses the same cover before hiding
the layers. A missing cover acknowledgement still permits the mandatory
hides while ownership is unchanged. Another writer, a different route or
a lost bridge stops subsequent writes. Codes 36 and 37 now propagate to
the controller even when the change happens during cleanup.

#### Previous-session warning

The [controller](../src/main.cpp) creates an empty
`NBT_DATA_DIR/6wa-hybrid.pending` marker on the first observation of a
Hybrid plate in use. The marker is advisory and contains no identifiers.
A verified Hybrid redraw followed by confirmed release removes it. A
probe, a colour chart alone, a Vector drawing, an interrupted transfer
or a route change cannot establish release of that picture. On a
route change the previous presentation is no longer evidence of
ownership. The next session must post its own Hybrid gauge.

If the marker remains, a cold Clear or an otherwise successful F30 6WA
release reports **Check old Hybrid layer**. The app cannot detect an
interrupted pre-25 session this way. A missing data directory, a failed
write or an abrupt kill before the controller sees the first plate
can also prevent a warning. A marker can outlast an actual picture.
It never permits an automatic hide of an unowned handle. See
[parked recovery](F30.md#after-an-interrupted-stop).

#### Verification

The stock v0.48.0 shutdown routine was tested separately from the active
bridge, which used simulated replies. Host code exercised both renderers.

| Test | Result |
| --- | --- |
| Wait for release after Clear, rendering or fit change | 18/18 completed. |
| Direct Stop or Stop before release completed | 45/45 reported unconfirmed cleanup. The Manager shutdown ordering is unchanged. |
| Competing writer during release | 24/24 stopped writing and returned 36. |
| Lost link during release | 6/6 returned 37. |
| Missing hide reply | 6/6 returned 38. |
| Lost shield result with responsive bridge afterward | 3/3 still performed the mandatory hides. |
| ARM bridge timing and fault tests | 60 cases, 105 completed presentations. No superseded selection was posted after a newer one was read. |
| Native CT-M-01 replay | 30 ordered Hybrid changes with a blank cover and no partial gauge. The preceding build showed a foreground alone in all 30. |

These checks do not certify physical display timing. During direct Stop
and simulated lost replies a brief foreground-only interval remained
possible in the bridge trace. A Manager change is still needed for a
reliable direct Stop.

## Proposed Manager change

Keep the existing host responsible for the app’s MOST socket through a bounded, cooperative shutdown. Use a supervisor-owned stop loop or a narrowly scoped callback from the existing child wait. Preserve the existing log drain and process reaping.

- Poll both the output pipe and the live MOST descriptor. Process bounded batches through the existing MOST service with the signed permissions, destination checks, rate limits and normal results. Avoid running unrelated launch, resume or resource acquisition logic during shutdown.
- Keep the original [five-second child deadline](https://github.com/NBTFoundry/manager/blob/v0.60.6/include/nbt/process.h#L43) and [outer worker deadlines](https://github.com/NBTFoundry/manager/blob/v0.60.6/src/worker/install_supervisor.cpp#L121-L144). Recheck monotonic time and child state between batches. Account for blocking DSI calls. Traffic must never extend the deadline.
- Stop servicing requests on confirmed child exit, broken IPC, loss of authorization or deadline expiry. Retain the current handling for paused apps and forced termination. Never replay queued writes after ownership changes. Manager should issue no unsolicited display clears.

## Regression plan for upstream

1. Exercise the full app host with a test child, a fake MOST service and a Stop initiated through the worker. Verify the child receives `SIGTERM`, the fake service sees each permitted request once and the child receives each matching result before exit. Include the normal five-command bitmap sequence with 19 and the three-command vector sequence.
2. Repeat with a rejected request, an unavailable link and a missing result. Confirm the host reports real errors, honors policy and leaves the deadline unchanged. Separately test a paused child, a child with no MOST grant, heavy log output and a child that ignores termination.
3. Replay the four-launch sequence against a persistent terminal. Check the original image after each clean Stop and inspect both layers after restart. Simulate an ownership change and assert that cleanup never touches the next producer’s display.
4. Validate on a parked vehicle with the exact Manager version recorded. Check factory content before and after Stop. Keep bitmap projection and colour alignment as separate acceptance checks.
