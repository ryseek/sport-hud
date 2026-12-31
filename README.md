# Sport HUD

Sport HUD shows engine speed, gear and other car data on the windshield
of a BMW with NBT Evo and a compatible factory HUD. It runs through
[NBT Manager](https://github.com/NBTFoundry/manager) and offers six layouts.

<p align="center">
  <img src="docs/sport-hud-demo.gif" width="720" alt="G-Meter, Output, Warm-up, Shift, M View and Classic projected on the windshield at night"><br>
  <em>Six Sport HUD layouts on the windshield, filmed in Park.</em>
</p>

**[Sport HUD 1.1.9 prerelease](https://github.com/ryseek/sport-hud/releases/tag/v1.1.9) · sequence 21**
fixes missing F30 6WA digits, adds an experimental bitmap option and
updates the RPM colours across all six layouts. **HUD profile** replaces
**HUD transport**. [Check your profile after updating](#choosing-a-hud-profile).

Sport HUD requires stock NBT Manager 0.28.1 or later on the car (bridge 1.21).

[Update from a file (.nbt)](https://github.com/ryseek/sport-hud/releases/download/v1.1.9/SportHUD-1.1.9.nbt) ·
[First install (.zip)](https://github.com/ryseek/sport-hud/releases/download/v1.1.9/SportHUD-Phone-1.1.9.zip) ·
[Installation instructions](#install-or-update-from-a-file)

**F30 6WA owners** can check the colours while parked. In display mode,
select **OPTION → 6WA colour calibration → show**. Choose **off** to
restore the gauge. [See the chart and photo instructions](docs/COLOUR-CALIBRATION.md).

## F30 6WA layouts in Drive

These HMIEmu captures show the 126 × 77 gauges with simulated fourth gear,
60 km/h and 4,650 RPM. The separate factory speed display in the test
stays at zero. The F30 6WA route and size replies are simulated.

| Layout | Vector (default) | Bitmap (experimental) |
| --- | :---: | :---: |
| Classic | ![Classic in vector mode](docs/f-series/6wa-1.1.9/vector-classic.png) | ![Classic in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-classic.png) |
| G-Meter | ![G-Meter in vector mode](docs/f-series/6wa-1.1.9/vector-g-meter.png) | ![G-Meter in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-g-meter.png) |
| Output | ![Output in vector mode](docs/f-series/6wa-1.1.9/vector-output.png) | ![Output in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-output.png) |
| Warm-up | ![Warm-up in vector mode](docs/f-series/6wa-1.1.9/vector-warm-up.png) | ![Warm-up in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-warm-up.png) |
| Shift | ![Shift in vector mode](docs/f-series/6wa-1.1.9/vector-shift.png) | ![Shift in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-shift.png) |
| M View | ![M View in vector mode](docs/f-series/6wa-1.1.9/vector-m-view.png) | ![M View in bitmap mode](docs/f-series/6wa-1.1.9/bitmap-m-view.png) |

The default vector mode uses white and two orange shades. Bitmap mode
adds yellow and red to the RPM bars. The moving digits still use the
factory palette. [See the 1.1.9 simulator checks](docs/F30.md#119-simulator-checks).

[See gear changes and parking recovery on 6WA and 6WB](docs/F30.md#what-we-verified-in-the-simulator).
[Compare the old and revised margins](docs/F30.md#windshield-margins-after-117).

An [F30 owner confirmed all six layouts on the windshield in 1.1.5](https://github.com/ryseek/sport-hud/issues/2#issuecomment-8110743080)
using **`f30-6wa`**. The [owner's 1.1.7 photos](https://github.com/ryseek/sport-hud/issues/2#issuecomment-8152060855)
helped us adjust the margins. The revised fit, day and night colours and
F-series Drive behaviour still need in-car confirmation.
On a confirmed F30 6WA, keep that profile if it works. Follow the
[parked self-test](docs/F30.md#manual-f30-6wa) to check the measured size.
The 120 × 72 and 128 × 77 buffers keep the earlier artwork.

## G30 test results

We tested **1.1.5 in Park** on a BMW G30 with a factory HUD and NBT Evo
`ID5_2111-540-2142A Build 28`. We launched Sport HUD before starting
the engine and left **HUD transport** on **auto**.

| Test | Result on this G30 |
| --- | --- |
| Automatic detection | Sport HUD recognized KOMBI video from the B009 announcement in 1 ms. |
| Engine start | The car initially offered only the instrument cluster. Sport HUD retried and posted the first M View frame 2.37 seconds after detecting engine start. |
| Parking assistance | While the car stayed in P, Sport HUD cleared the image when parking assistance activated (`PDCStatus=1`). It posted the first new frame 2.36 seconds after the status returned to 2. |
| Engine shutdown | The car switched back to the cluster. Sport HUD logged code 20 and retried until stopped. |

These timings describe one session. We still need in-car verification of
6WB projection, G01 compatibility and recovery after third-party
CarPlay guidance. MGU head units are outside this build's scope.

## Choosing a HUD profile

Stop Sport HUD in App Manager, highlight it and open **OPTION → HUD profile**.
Choose the cluster fitted to your car and restart Sport HUD.

| HUD profile | Hardware | Additional setting |
| --- | --- | --- |
| `auto` (default) | KOMBI video or F-series MOST | Uses the existing discovery rules. |
| `g30-video` | G30 factory HUD | Manual video override. |
| `f30-6wa` | F30 6WA, buffers 5 and 6 | **F30 6WA rendering** → `vector` (default) or `bitmap` (experimental). |
| `f30-6wb` | F3x 6WB | **6WB layout** → `nbt` (default) or `classic`. |
| `f10-6wa` | F10/F11 6WA, buffers 4 and 5 | Vector only. Simulated dimensions, no physical HUD verification. |
| `f10-6wb` | F10 6WB | **6WB layout** → `nbt` (default) or `classic`. |

On update, Manager retains `auto` and `f30-6wa`. Retired choices reset to
`auto`. To restore a manual override, replace `video` with `g30-video`
or `6wa-f11` with `f10-6wa`. For `6wb-nbt` or `6wb-classic`, select your
body and the corresponding **6WB layout**. These options apply at the next
start. Auto ignores both manual options.

**F30 6WA bitmap mode** draws a colour background once per layout and updates
the gauges with polygons. It requires two verified 126 × 77 buffers and a
250 × 116 picture frame. [Check the sizes while parked](docs/F30.md#manual-f30-6wa)
before enabling display mode. The combination has been tested in HMIEmu only.
Keep **vector** for the established F30 path or if the size check fails.

All profiles require a compatible NBT Evo running NBT Manager and a factory HUD.
The 6WB layout describes the cluster's navigation configuration.
See the [parked test and limits](docs/F30.md).

**F-series startup.** Auto requires matching size replies. The compact
126 × 77 picture can be either a 6WA windshield or a 6WB Classic icon.
Sport HUD checks the bitmap parent before enabling layers. It also listens for
changes between cluster and HUD guidance. For a blank display, use
[observe mode](docs/F30.md#observe-bmw-navigation) to check which buffers
the factory navigation uses while parked.

Only a manually selected `f30-6wa` in vector mode can use a [fixed 120 × 72 layout](docs/F30.md#manual-f30-6wa)
when both size queries go unanswered. Choose it only on a known F30 6WA.
An incomplete, refused or conflicting response still prevents drawing.

**F-series startup checks.** Run **self-test** in Park at zero speed. It leaves the
display unchanged. After a successful check, stop the app, select **Start
mode → display** and restart while parked. Display accepts forward gears
at speed. Both modes require parking status 0 or 2. With **Auto resume**
on, the gauges pause for Reverse, active parking sensors or a recognized
camera and resume after the readings are clear for 500 ms. A brief data
gap can also recover. After a takeover or lost connection, restart in Park
once the cause has cleared.
See [status messages and recovery](docs/F30.md#startup-and-recovery).

**6WB uses two layers.** Sport HUD uploads the dial artwork once and
updates the moving readings with polygons. Since 1.1.7 the gear changes on
the same layer as RPM. A layout change refreshes the background.
In HMIEmu the 1.1.3 renderer reached **4.6–9.8 FPS**
across six layouts, with a peak of **77 MOST commands per second**. See
[measurements and limitations](docs/F-SERIES-LAYERS.md#sport-hud-113).
In 6WA vector mode the app redraws the polygon picture when it changes.

The package requests car data, including the iDrive screen context for camera detection, and MOST read and send permissions
on Manager bridge 1.21 or later. The `52/00 CFF` permission is receive-only. Send access covers size queries, bitmap
upload, visibility and frame updates on terminals 82/00 and 82/02.
The package requests polygon drawing and buffer switching on both terminals.
The video transport's optional [passive Guidance monitor](docs/RECOVERY.md)
remains read-only.

[Latest stable release](https://github.com/ryseek/sport-hud/releases/latest) ·
[Build and test](docs/BUILD.md)

## Install or update from a file

Use the [official NBT Manager app for iPhone or Android](https://github.com/NBTFoundry/mobile-app) with a paired car running NBT Manager.

Head unit changes can require professional recovery.

1. For a first install, extract the **SportHUD-Phone** ZIP on your phone. For an update, download the **.nbt** file directly. Use files from the same version.
2. Park in P, keep iDrive powered and connect the phone to the car. Stop any running copy of Sport HUD. Leave automatic start off, disconnect Android Auto and cancel guidance.
3. For a **first install**, open **Car → Developer keys → Pick a key file**, choose `SportHUD-G30.pem` and tap **Send to the car**. Approve in iDrive only if both screens show `47df a308 cf2f 1c97`. For an update, keep the installed app and its existing key.
4. Open **More → Downloads**. Tap **Add a file** if the list is empty or **Add file** otherwise. Select the Sport HUD `.nbt` file from your phone.
5. Open **Apps → Sport HUD**, select **Install** or **Update**, check the version and permissions on the car, then confirm in iDrive. On an untested car, select **self-test** before starting Sport HUD.

Approving a developer key lets the car accept other packages signed with that key, subject to your approval. NBT Manager verifies the package signature on the car.

If you used Gauges, Sprint or Afterburner in 1.0.0, the first start uses Classic. Select your preferred layout once. For display settings see the [profile migration notes](#choosing-a-hud-profile).

## Choose the output

With the app stopped, select **OPTION → HUD profile**. The default is **auto**.
On a G30, **g30-video** is the manual override. For an F-series HUD, use the separate
[parked MOST test procedure](docs/F30.md). The following connection and
recovery instructions apply to video.

## Check a video vehicle

Stay in P and enable navigation display in the HUD. Use the factory instruments as your reference.

1. With Sport HUD stopped in App Manager, highlight the app and choose **OPTION → Start mode → self-test**. Leave automatic start off.
2. Start the app. Read the status beside Sport HUD in App Manager. For details, open **Apps → Sport HUD → Show log** on the paired phone. Look for `HUD_CHECK`, `DISPLAY`, `SINK` and `REFUSE` lines.
3. **Stop** the app when finished. The result stays visible until Stop. Changing Start mode takes effect on the next launch.
4. Only after a successful check, choose **Start mode → display**, restart while parked, compare the gear and idle RPM with the instruments and verify **Stop** clears the image. Stop if anything looks wrong.

| Status | Meaning |
| --- | --- |
| HUD link OK 277x160 | The expected HUD video output responded, the Screen checks passed and the supervisor reported clean shutdown. |
| Select HUD navigation | The car selected the instrument cluster. Check BMW's HUD navigation setting. |
| HUD format unsupported | The reported size or destination differs. Read the SINK line in the log. |
| Test requires Park / HUD busy | Park in P or release the active display user before retrying. |
| No gear, parking or guidance data | Check Manager's car data service and the app log. |
| HUD cleanup failed | Leave Sport HUD stopped and investigate the log before any further use. |

Self-test checks the car data needed for handoff, the secondary 800 × 480 display and the 277 × 160 HUD connection. It temporarily takes the display lease, uses a network alias and exchanges display messages. It opens no display window, sends no Guidance commands and draws no frames. A pass cannot verify the projected image, sensor accuracy or handoff on a particular vehicle.

Display is the default for new installs and upgrades from 1.0.0 or 1.0.1. Updates from 1.0.2 or newer keep the selected Start mode. Both modes repeat the checks on each launch. Firmware is logged for diagnosis. The package keeps the original compatibility ID so existing installations can update.

## If the HUD does not come back

In Park, check that **Auto resume** and navigation display in the HUD are
enabled. Before restarting the app, open **Apps → Sport HUD → Show log**
on the paired phone. Save one continuous log covering the interruption
and at least 30 seconds after it ends.

- `HUD_AUTO selected=video evidence=B009` confirms Auto recognized KOMBI video.
  `HUD_MOST selection=auto` identifies an F-series profile.
- `SINK` shows which display the car offered. Code 20 means Sport HUD
  received the cluster instead of the windshield HUD. Since 1.1.3,
  video mode with **Auto resume** on keeps checking every 30 seconds
  after the usual five retries while code 20 persists.
- `HUD_STATE` records what is blocking output. `HUD_RECOVERY` records retry
  delays and detected engine starts.
- `HUD_EVENT` records the first frame, progress and cleanup. An increasing
  post count confirms renderer activity, but cannot confirm what appeared
  on the windshield.

If you report an issue, describe what disappeared and when. Remove personal
information from the log before sharing it.

## Layouts

Warm-up keeps the last valid oil and engine temperatures independently for
up to 30 seconds. A new reading replaces the displayed value immediately.
Once a reading expires, its field shows dashes. RPM, gear and parking
checks retain their three-second limits.

The RPM bars progress from white to yellow in the last 500 RPM before the
red band, then red. With the default settings, yellow starts at 4,500 RPM
and red at 5,000. [F-series polygon colours](docs/F30.md) depend on the cluster.
Output shows estimated power in kW, calculated from torque and RPM.

These previews show the video renderer with simulated readings in fourth gear at 4,650 RPM.

| Classic | G-Meter | Output |
| :---: | :---: | :---: |
| ![Classic rev arc and gear](docs/classic.png) | ![G-Meter with lateral and longitudinal acceleration](docs/g-meter.png) | ![Torque and estimated power](docs/output.png) |
| **Warm-up** | **Shift** | **M View** |
| ![Oil and engine temperatures](docs/warm-up.png) | ![Shift lights and gear](docs/shift.png) | ![Numbered tachometer with a large gear indicator](docs/m-view.png) |

In **App Manager**, highlight Sport HUD and press **OPTION → HUD layout**. You can also change the accent, brightness, RPM scale, red band and automatic resume after an interruption. The red band defaults to 5,000 RPM on a 6,000 RPM scale and cannot exceed the scale maximum.

## How it works

The [controller](src/main.cpp) reads car data through NBT Manager and sends frames to the [renderer](renderer) over a private shared memory channel. In video mode, the renderer uses the factory navigation video channel and a temporary network alias. On [F-series](docs/F30.md) it draws polygons for 6WA. The optional 6WA bitmap mode and both 6WB modes add a fixed colour background. Guidance, reverse, parking sensors and other display users can interrupt output. If the readings or handoff look wrong, stop Sport HUD and save the app log.

## License and credits

[PolyForm Noncommercial 1.0.0](LICENSE.md) · [Credits and third-party notices](NOTICE.md)

[ryseek](https://github.com/ryseek) developed Sport HUD and the [G30 display code](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/4ce1cbed3d142b4ad941683794fa744695350d2f), including [windshield HUD support](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/677208b11b5cf64c9446bffa412dcadb91da8e8a).

The renderer also uses NBT-AAD’s [J29 route guidance template](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/blob/001f4d81e39693fdfab44404ec4d1faa16ab9fe2/milestone-7/src/kombi_graph_template.hpp). The template carries the following notice.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
