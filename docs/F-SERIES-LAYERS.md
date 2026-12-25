# F-series HUD rendering in HMIEmu

The fastest approach we tested keeps the stationary artwork on the cluster
and sends only the moving parts. On F30 6WA, the six layouts ran at **1.92
to 6.43 FPS** using polygon layers. On F30 and F10 6WB, a bitmap behind a
polygon layer reached **6.08 to 11.40 FPS**. Each of the five configurations
peaked at **79 outgoing MOST commands in one second**.

These are emulator experiments. The [1.1.2 test package](F30.md) still
redraws a complete polygon picture on 6WA or uploads a new bitmap on 6WB.
Its [player](../renderer/most_hud.hpp) waits at least 500 ms between update
starts and requires Park. The experiments used a separate local sender.

## Compare the six layouts

Each row shows the same readings at 4,650 RPM in fourth gear. The left
column is the original video artwork. The other columns show the F30
emulator output enlarged for comparison. Classic in a column heading
identifies the cluster's navigation configuration. Classic in the first
row is the name of the tachometer.

![Six Sport HUD layouts side by side, from the video reference through F30 6WA, 6WB NBT and 6WB Classic](f-series/layouts.png)

## Measured frames per second

| Layout | F30 6WA | F30 6WB NBT | F30 6WB Classic | F10 6WB NBT | F10 6WB Classic |
| --- | ---: | ---: | ---: | ---: | ---: |
| Classic | 2.61 | 8.24 | 8.26 | 8.53 | 8.31 |
| G-Meter, fixed acceleration | 6.43 | 8.63 | 8.70 | 8.70 | 8.63 |
| Output | 4.13 | 6.09 | 6.18 | 6.08 | 6.12 |
| Warm-up | 4.78 | 7.71 | 7.79 | 7.93 | 7.68 |
| Shift | 1.92 | 6.48 | 6.48 | 6.54 | 6.51 |
| M View | 3.02 | 11.40 | 11.02 | 11.36 | 11.14 |
| G-Meter, acceleration and RPM changing | — | 4.88 | 4.84 | 4.88 | 4.92 |
| Classic, full polygon redraw | — | 3.89 | 3.87 | 3.90 | 3.91 |

The last two rows are additional 6WB tests. For a moving G-Meter, use the
**4.84 to 4.92 FPS** row. Updating the dot, vector and acceleration reading
alongside RPM took 16 commands per frame, up from nine with acceleration
held at 0.52 g. The full polygon redraw shows the cost of resending the
Classic dial and gear every time.

### Why the rates differ

| Commands per update | Classic | G-Meter | Output | Warm-up | Shift | M View |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 6WA | 28–31 | 11–13 | 18–20 | 16–17 | 26–60 | 19–40 |
| 6WB, both configurations | 7–12 | 9 | 12–13 | 10 | 12 | 6–15 |

One update includes all calls to clear, set drawing state, draw and switch
buffers. Shift was the most expensive 6WA layout because it drew the lit
segments individually. The 6WB experiment used continuous bands, visible
in the comparison above. M View needed more calls near the redline as
additional lamps lit up. Its average FPS over a sweep can therefore be
higher than the rate it sustains near the redline.

## How the layers work

**F30 6WA** uses [polygon artwork](../renderer/wa_dials.hpp) throughout.
The cluster supplies the palette. Three pictures can overlap in the main
area, with a fourth strip below. The RPM test kept the rear and front
pictures in place and changed the middle picture.

| 6WA image pair | Role in the experiment |
| --- | --- |
| 14 / 15 | Rear artwork, including the fixed gear |
| 5 / 6 | Changing digits, lamps and bars |
| 7 / 8 | Fixed foreground details and masks where needed |
| 9 / 10 | Independent lower strip, tested separately with temperatures |

**6WB** uses one full-colour background and two alternating polygon buffers.
On Classic, two overlapping polygon layers kept the underlying marks
visible. On NBT, displaying the arrow layer darkened most of the picture
underneath. The bitmap and guidance icon worked together on both profiles.

| 6WB profile | MOST terminal | Background pair | Moving pair |
| --- | --- | --- | --- |
| NBT | `82/02` | 44 / 45 | 31 / 32 |
| Classic | `82/00` | 19 / 20 | 5 / 6 |

The sender uploads the background once using `0xC05`. The measured upload
took **0.79 to 1.42 seconds**. Changes to values drawn into the background,
such as gear or temperature, can incur that cost again. The moving layer
uses the same sequence on both families.

1. Clear the hidden buffer with `0x220`. Reusing a polygon ID alone left old marks on 6WB.
2. Select the colour with `0x21B` and draw the changed shapes with `0x21D`.
3. Switch buffers with `0x20E` once the picture is complete.

The [signed permissions](../release/package.args) omit polygon drawing on
`82/02` and the `0x21C` setup call used on both 6WB terminals. An integrated
version would need to account for those calls, check the extra surfaces
and yield them when factory guidance takes over.

## Placement on the windshield

These full HUD captures show the factory speed separately from the Warm-up
gauge. The emulator supplied 60 km/h on 6WB and 0 km/h on 6WA. Those values
are independent of the test readings. All five runs restored the original
HUD image pixel for pixel on stop.

![Full F30 and F10 HUD captures showing Warm-up beside the factory speed on both 6WB configurations and F30 6WA](f-series/placement.png)

## How we checked the 100-command limit

The [stock Manager v0.48.0 MOST bridge](https://github.com/NBTFoundry/manager/blob/v0.48.0/docs/most-bridge.md#sending)
allows 100 sends per second. The local sender used one clock across all
layers and waited at least **12.8 ms** after each send. It never tried to
catch up with a burst. For every send at time `t`, we counted commands in
`(t − 1 s, t]`. The peak was 79 in every run across 16,816 outgoing calls,
including setup, bitmap parts, swaps and cleanup. The count excludes
replies, unrelated traffic and the emulator's factory navigation fixture.

Each case repeated the following RPM sequence twice, with 24 changes in
total. Gear, torque and temperatures stayed fixed. Output recalculated
estimated power at 340 Nm.

```text
2600  2900  3300  3850  4250  4650  5300  4400  3150  1850  1550  2250
```

We divided 23 intervals by the elapsed wall time between the first and
last changes. On 6WA, we timed the arrival of the firmware's HUD drawing
lists and replayed them to verify the pixels. On 6WB, we timed changes in
the rendered HUD captures. All 912 timed updates appeared in order, and
the second sweep matched the first pixel for pixel. The [measurement
CSV](f-series/measurements.csv) includes timings and call counts for all
38 cases.

These short runs exclude startup from FPS. They used simulated vehicle
inputs, an initialized navigation session and simulated 6WA routing.
Stock Manager transport overhead, projection on the glass and behaviour
with competing apps still need in-car verification. See the
[parked test procedure and firmware limits](F30.md).
