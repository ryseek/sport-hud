# Sport HUD

Sport HUD shows engine speed and gear on the windshield display of an equipped BMW with NBT Evo. Run it through [NBT Manager](https://github.com/NBTFoundry/manager) or directly from **Media/Radio**. Both editions share the same six layouts.

<p align="center">
  <img src="docs/sport-hud-demo.gif" width="720" alt="G-Meter, Output, Warm-up, Shift, M View and Classic projected on the windshield at night"><br>
  <em>Six Sport HUD layouts on the windshield, filmed in Park.</em>
</p>

**[Sport HUD 1.1.1](https://github.com/ryseek/sport-hud/releases/tag/v1.1.1) improves automatic recovery.**
With **Auto resume** enabled, Sport HUD retries temporary connection failures
up to five times. If the car initially offers the instrument cluster, the app
waits for the 277 × 160 windshield HUD. It can retry again when it detects
the engine starting in Park.

The NBT Manager edition was tested on a BMW G30 with a factory HUD, NBT Evo
`007.039.008` and `ID5_2111-540-2142A Build 28`. The HUD came up after
engine start and yielded to parking view in reverse. Automatic recovery
after third-party CarPlay guidance remains unverified.

Both editions are experimental and check the navigation video interface at runtime. The standalone Media/Radio plugin has only been tested in emulation. G01 X3 compatibility remains unverified. Cars with MGU head units are outside this build's scope.

| Edition | Requirements | Installation |
| --- | --- | --- |
| NBT Manager | NBT Manager on the car and a paired phone | [Download 1.1.1](https://github.com/ryseek/sport-hud/releases/tag/v1.1.1) · [Install from a file](#install-or-update-from-a-file) |
| Standalone | Matching NBT Evo libraries and existing administrative access to the head unit | [Download 1.1.1](https://github.com/ryseek/sport-hud/releases/download/v1.1.1/SportHUD-Standalone-1.1.1.zip) · [SHA-256](https://github.com/ryseek/sport-hud/releases/download/v1.1.1/SportHUD-Standalone-1.1.1.zip.sha256) · [Media/Radio plugin guide](standalone/README.md) |

Use one edition at a time. The standalone ZIP runs without NBT Manager and cannot be imported through the phone app. It has its own **Test HUD link** button. The instructions below cover the Manager edition.

[Build and test both editions](docs/BUILD.md)

## Install or update from a file

Use the [official NBT Manager app for iPhone or Android](https://github.com/NBTFoundry/mobile-app) with a paired car running NBT Manager.

Head unit changes can require professional recovery.

1. Download [SportHUD-Phone-1.1.1.zip](https://github.com/ryseek/sport-hud/releases/download/v1.1.1/SportHUD-Phone-1.1.1.zip) and extract it on your phone. For an update, you can download just [SportHUD-1.1.1.nbt](https://github.com/ryseek/sport-hud/releases/download/v1.1.1/SportHUD-1.1.1.nbt).
2. Park in P, keep iDrive powered and connect the phone to the car. Stop Sport HUD in both editions if installed. Leave automatic start off, disconnect Android Auto and cancel guidance.
3. For a **first install**, open **Car → Developer keys → Pick a key file**, choose `SportHUD-G30.pem` and tap **Send to the car**. Approve in iDrive only if both screens show `47df a308 cf2f 1c97`. For an update, keep the installed app and its existing key.
4. Open **More → Downloads**. Tap **Add a file** if the list is empty or **Add file** otherwise. Select `SportHUD-1.1.1.nbt` from your phone.
5. Open **Apps → Sport HUD**, tap **Install 1.1.1** or **Update to 1.1.1**, then confirm in iDrive. On an untested car, select **self-test** before starting Sport HUD.

Approving a developer key lets the car accept other packages signed with that key, subject to your approval. NBT Manager verifies the package signature on the car.

If you used Gauges, Sprint or Afterburner in 1.0.0, the first start uses Classic. Select your preferred layout once. The other settings carry over.

## Check a new vehicle

Stay in P, enable navigation display in the HUD and keep the Media/Radio plugin stopped. Use the factory instruments as your reference.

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

Display is the default for new installs and upgrades from 1.0.0 or 1.0.1. Updates from 1.0.2 and 1.1.0 keep the selected Start mode. Both modes repeat the checks on each launch. Firmware is logged for diagnosis. The package keeps the original compatibility ID so existing installations can update.

## If the HUD does not come back

In Park, check that **Auto resume** and navigation display in the HUD are
enabled. Before restarting the app, open **Apps → Sport HUD → Show log**
on the paired phone. Save one continuous log covering the interruption
and at least 30 seconds after it ends.

- `SINK` shows which display the car offered. Code 20 means Sport HUD
  received the cluster instead of the windshield HUD.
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

The [Manager controller](src/main.cpp) reads car data through the Manager bridge. The [standalone controller](standalone/app.cpp) subscribes through BMW's app framework. Both send frames to the [renderer](renderer) over a private shared memory channel. The renderer uses the factory navigation video channel and a temporary network alias. Guidance, reverse, parking sensors and other display users can interrupt output. If the readings or handoff look wrong, stop Sport HUD and save the app log.

## License and credits

[PolyForm Noncommercial 1.0.0](LICENSE.md) · [Credits and third-party notices](NOTICE.md)

[ryseek](https://github.com/ryseek) developed Sport HUD and the [G30 display code](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/4ce1cbed3d142b4ad941683794fa744695350d2f), including [windshield HUD support](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/677208b11b5cf64c9446bffa412dcadb91da8e8a).

The renderer also uses NBT-AAD’s [J29 route guidance template](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/blob/001f4d81e39693fdfab44404ec4d1faa16ab9fe2/milestone-7/src/kombi_graph_template.hpp). The template and the standalone plugin’s framework declarations carry the following notice.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
