# F-series HUD rendering in HMIEmu

## Drive in 1.1.7

On 6WB the gear now shares the polygon layer with RPM. A gear change
alone leaves the bitmap in place. See the [five-configuration Drive
test](F30.md#what-we-verified-in-the-simulator) for captures and traffic
counts. The 1.1.3 measurements below describe the earlier renderer.

## F30 6WA in 1.1.6

See the [126 × 77 layout comparison and command counts](F30.md#stock-f30-6wa)
for the current F30 6WA renderer. It redraws a changed picture with polygons.
The layered 6WA measurements below describe an earlier experiment.

## Sport HUD 1.1.3

Version 1.1.3 introduced a bitmap background and a moving polygon layer on
6WB. In that version the background contains the dial artwork, labels and gear. RPM, torque,
estimated power, both temperature readings and the G-Meter needle, dot and
digits update through the icon buffers. Repeated readings that produce the
same shapes require no transfer. Layout changes reload the background.

**Displayed frames per second in HMIEmu** with Auto selected, measured from
changes to the firmware's HUD image after the background loaded.

| Layout | F3x NBT | F3x Classic | F10 NBT | F10 Classic |
| --- | ---: | ---: | ---: | ---: |
| Classic | 7.27 | 7.27 | 7.17 | 7.14 |
| G-Meter | 4.63 | 4.65 | 4.76 | 4.61 |
| G-Meter, acceleration changing | 4.75 | 4.75 | 4.73 | 4.73 |
| Output | 4.70 | 4.67 | 4.75 | 4.71 |
| Warm-up | 4.94 | 4.84 | 4.92 | 5.00 |
| Shift | 5.81 | 5.85 | 5.74 | 5.65 |
| M View | 9.77 | 9.81 | 9.81 | 9.82 |

The production controller and renderer ran as host builds against HMIEmu
through a local Manager protocol peer. The signed ARM renderer produced
the same background and polygon bytes as the host in separate replay tests.
The peak across completed Auto and manual runs was **77 outgoing commands
in one second**, including setup and cleanup. The sender spaces all 6WB
commands by at least 13 ms and waits for each bitmap segment acknowledgement.

The [1.1.3 results](f-series/6wb-1.1.3.csv) use the RPM sweep below. Each
next sample followed the preceding swap. We measured the intervals from
the first visible change to the last. The moving G-Meter test also changed
both acceleration axes. Separately arriving readings can trigger an extra
swap. These are short emulator runs with simulated car inputs. In-car
rates and windshield projection need testing.

On one F10 NBT run the emulator graphics process exited and a bitmap
acknowledgement timed out. Sport HUD stopped the transfer. A fresh run
completed in Auto and manual modes. All four completed runs matched the
manual layout captures and restored the baseline after Stop.

## Earlier rendering experiments

The captures and timings below came from a separate sender. In particular,
the experimental 6WA layering and the faster fixed-acceleration G-Meter
benchmark differ from the [1.1.3 app](F30.md). The app still redraws a
complete changed polygon picture on 6WA, at most twice a second.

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

The [1.1.3 permissions](../release/package.args) include polygon drawing,
style setup and swaps on both 6WB terminals. The production renderer
checks the extra surfaces before drawing and yields to another writer.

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
