# F30 6WA colour calibration

Sport HUD 1.1.8 and later can show a numbered colour chart on the windshield.
It helps us see how your cluster draws the same colours by day and at
night. The chart leaves BMW settings and your chosen HUD layout unchanged.

## Show the chart

1. Stay in **P at 0 km/h** with the engine running. Close the camera,
   cancel route guidance and stop other HUD apps.
2. Run Sport HUD in **display** mode. Keep `f30-6wa` if it already works.
   If this is your first test, [check the two buffer sizes](F30.md#manual-f30-6wa)
   before starting display mode.
3. In iDrive App Manager, highlight **Sport HUD** and select
   **OPTION → 6WA colour calibration → show**. The chart appears without
   restarting the app.

![HMIEmu example with numbers 0 through 5 on top and 6 through 11 below](f-series/6wa-fit/calibration.png)

Each number identifies the patch **above** it. Some patches may be blank.
This earlier emulator capture predates the colour correction. The [owner’s photos and corrected emulator](F30.md#colour-and-contrast-after-117) also show 7 as dark against black.

## What to share

While parked, take one photo in daylight and one at night. Keep the whole
chart and the factory speed visible. Please [attach both photos to issue #2](https://github.com/ryseek/sport-hud/issues/2)
and note how **4**, **5**, **6**, **7** and **11** look to your eyes. If a number is cut
off or another patch shows a different colour, mention its position.

**Choose off when finished.** The gauge returns immediately. Leaving Park
also hides the chart, but Manager remembers **show** and will display it
again when you park.

If the chart never appears, check **Apps → Sport HUD → Show log** on the
phone. The chart requires two measured F30 6WA buffers. It also works
when Auto detects that profile. The unverified fallback, F10/F11, 6WB
and video profiles keep their gauges.
