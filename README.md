# Sport HUD

Sport HUD shows engine speed, gear and other car data on the windshield
of a BMW with NBT Evo and a compatible factory HUD. It runs through
[NBT Manager](https://github.com/NBTFoundry/manager) and offers six layouts.

<p align="center">
  <img src="docs/sport-hud-demo.gif" width="720" alt="G-Meter, Output, Warm-up, Shift, M View and Classic projected on the windshield at night"><br>
  <em>Six Sport HUD layouts on the windshield, filmed in Park.</em>
</p>

**[1.1.3 prerelease](https://github.com/ryseek/sport-hud/releases/tag/v1.1.3)**
requires stock NBT Manager 0.28.1 or later on the car (bridge 1.21).
We verified package compatibility with 0.28.1 and 0.48.0. The Warm-up layout keeps the last valid
oil and engine temperatures independently for up to 30 seconds. A new
reading replaces the displayed value immediately. Once a reading expires,
its field shows dashes. RPM, gear and the parking checks retain their
three-second limits.

**One app for video and MOST.** In 1.1.3 sequence 15, **auto** checks
F-series HUD surfaces before drawing. Choose **OPTION → HUD transport**
while stopped. For the original G30 setup, select **video** explicitly.
Manager preserves an existing transport choice on update.

| Setting | Intended hardware | Evidence |
| --- | --- | --- |
| `auto` (default) | F-series MOST | Size queries only until a match. If unresolved, choose a profile manually. |
| `video` | G30 with factory HUD | 1.1.1 tested in a car. 1.1.3 has bench coverage. |
| `6wb-nbt` | F3x or F10 6WB, NBT layout | Layered rendering in HMIEmu. Parked tests only. |
| `6wb-classic` | F3x or F10 6WB, Classic layout | Layered rendering in HMIEmu. Parked tests only. |
| `f30-6wa` | Stock F30 6WA | Six vector layouts in HMIEmu with simulated routing. Parked tests only. |

All profiles require a compatible NBT Evo running NBT Manager and a factory HUD.
The 6WB layout means the cluster's display configuration. It does not enable
installation on a CIC head unit. See the [parked test and limits](docs/F30.md).
No F-series car has been verified with this build.

**F-series startup.** Auto requires matching size replies. Only a manually selected
`f30-6wa` can use a [fixed 120 × 72 layout](docs/F30.md#manual-f30-6wa)
when both size queries go unanswered. Choose it only on a known F30 6WA.
An incomplete, refused or conflicting response still prevents drawing.

Self-test can read HUD sizes in Park
at zero speed when parking status is indeterminate (`PDCStatus=2`).
It leaves the display unchanged. Drawing still requires `PDCStatus=0`.
Close the camera and cancel guidance before testing. With **Auto resume**
enabled, a brief data gap can recover in the same session. After a
takeover or a safety stop, use **Stop** and start again when clear.
See [status messages and recovery](docs/F30.md#startup-and-recovery).

**6WB now uses two layers.** Sport HUD uploads the dial artwork once and
updates the moving readings with polygons. A layout change refreshes the
background. In HMIEmu the integrated 6WB renderer reached **4.6–9.8 FPS**
across six layouts, with a peak of **77 MOST commands per second**. See
[measurements and limitations](docs/F-SERIES-LAYERS.md#sport-hud-113).
6WA still redraws the complete polygon picture when it changes.

The package requests car data, including the iDrive screen context for camera detection, and MOST read and send permissions
on Manager bridge 1.21 or later. Send access covers size queries, bitmap
upload, visibility and frame updates on terminals 82/00 and 82/02.
The package requests polygon drawing and buffer switching on both terminals.
The video transport's optional [passive Guidance monitor](docs/RECOVERY.md)
remains read-only.

[1.1.3 prerelease](https://github.com/ryseek/sport-hud/releases/tag/v1.1.3) ·
[Latest stable release](https://github.com/ryseek/sport-hud/releases/latest) ·
[Build and test](docs/BUILD.md)

Sport HUD is experimental. Version 1.1.1 was tested on a BMW G30 with
NBT Evo `007.039.008` and `ID5_2111-540-2142A Build 28`. It recovered
after engine start and yielded to parking view in reverse. Version 1.1.3,
G01 compatibility and recovery after third-party CarPlay guidance still
need in-car verification. MGU head units are outside this build's scope.

## Install or update from a file

Use the [official NBT Manager app for iPhone or Android](https://github.com/NBTFoundry/mobile-app) with a paired car running NBT Manager.

Head unit changes can require professional recovery.

1. For a first install, extract the **SportHUD-Phone** ZIP on your phone. For an update, download the **.nbt** file directly. Use files from the same version.
2. Park in P, keep iDrive powered and connect the phone to the car. Stop any running copy of Sport HUD. Leave automatic start off, disconnect Android Auto and cancel guidance.
3. For a **first install**, open **Car → Developer keys → Pick a key file**, choose `SportHUD-G30.pem` and tap **Send to the car**. Approve in iDrive only if both screens show `47df a308 cf2f 1c97`. For an update, keep the installed app and its existing key.
4. Open **More → Downloads**. Tap **Add a file** if the list is empty or **Add file** otherwise. Select the Sport HUD `.nbt` file from your phone.
5. Open **Apps → Sport HUD**, select **Install** or **Update**, check the version and permissions on the car, then confirm in iDrive. On an untested car, select **self-test** before starting Sport HUD.

Approving a developer key lets the car accept other packages signed with that key, subject to your approval. NBT Manager verifies the package signature on the car.

If you used Gauges, Sprint or Afterburner in 1.0.0, the first start uses Classic. Select your preferred layout once. The other settings carry over.

## Choose the output

With the app stopped, select **OPTION → HUD transport**. Use **video**
for the original G30 setup. For an F-series HUD, use the separate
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

- `SINK` shows which display the car offered. Code 20 means Sport HUD
  received the cluster instead of the windshield HUD. In 1.1.3,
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

These previews use the app's renderer with simulated readings in fourth gear at 4,650 RPM.

| Classic | G-Meter | Output |
| :---: | :---: | :---: |
| ![Classic rev arc and gear](docs/classic.png) | ![G-Meter with lateral and longitudinal acceleration](docs/g-meter.png) | ![Torque and estimated power](docs/output.png) |
| **Warm-up** | **Shift** | **M View** |
| ![Oil and engine temperatures](docs/warm-up.png) | ![Shift lights and gear](docs/shift.png) | ![Numbered tachometer with a large gear indicator](docs/m-view.png) |

In **App Manager**, highlight Sport HUD and press **OPTION → HUD layout**. You can also change the accent, brightness, RPM scale, red band and automatic resume after an interruption. The red band defaults to 5,000 RPM on a 6,000 RPM scale and cannot exceed the scale maximum.

## How it works

The [controller](src/main.cpp) reads car data through NBT Manager and sends frames to the [renderer](renderer) over a private shared memory channel. In video mode, the renderer uses the factory navigation video channel and a temporary network alias. On [F-series](docs/F30.md) it draws polygons for 6WA and places moving polygons over a bitmap background for 6WB. Guidance, reverse, parking sensors and other display users can interrupt output. If the readings or handoff look wrong, stop Sport HUD and save the app log.

## License and credits

[PolyForm Noncommercial 1.0.0](LICENSE.md) · [Credits and third-party notices](NOTICE.md)

[ryseek](https://github.com/ryseek) developed Sport HUD and the [G30 display code](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/4ce1cbed3d142b4ad941683794fa744695350d2f), including [windshield HUD support](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/677208b11b5cf64c9446bffa412dcadb91da8e8a).

The renderer also uses NBT-AAD’s [J29 route guidance template](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/blob/001f4d81e39693fdfab44404ec4d1faa16ab9fe2/milestone-7/src/kombi_graph_template.hpp). The template carries the following notice.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
