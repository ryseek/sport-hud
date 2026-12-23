# Building Sport HUD

Run commands from the repository root. The host tests work on macOS and Linux with Make, a C++11 compiler and Python 3.10 or later.

```sh
make test
```

This compiles the Manager controller and tests car data, six-layout selection, HUD handoff, the native menu resources and both packaging paths. Installer tests use temporary directories and simulated QNX commands. A fresh checkout needs no car, private keys or firmware for these tests.

## Verify the published package

The following example checks the 1.1.0 release. The Makefile defaults to
1.1.1 (sequence 5) for new builds. Omit the version and sequence overrides
when verifying a local 1.1.1 package.

The reference verifier is [NBT Manager v0.48.0](https://github.com/NBTFoundry/manager/tree/v0.48.0). Install OpenSSL development headers, zlib, zstd, Python and a C/C++ toolchain first. Manager pins zstd as a submodule. The following uses HTTPS for that checkout.

```sh
git clone --branch v0.48.0 --depth 1 https://github.com/NBTFoundry/manager.git ../manager
git -C ../manager -c submodule.third_party/zstd.url=https://github.com/facebook/zstd.git submodule update --init third_party/zstd
make -C ../manager build/nbt-verify
mkdir -p dist
curl -fL https://github.com/ryseek/sport-hud/releases/download/v1.1.0/SportHUD-1.1.0.nbt -o dist/SportHUD-1.1.0.nbt
make check-package MANAGER=../manager VERSION=1.1.0 SEQUENCE=4
```

The check verifies the signature, bridge capabilities, default settings and extracted files. Add `PREVIOUS=/path/to/SportHUD-G30-1.0.0.nbt` to exercise the 18 combinations of layout and gauge values from 1.0.0. Repeat with `PREVIOUS=/path/to/SportHUD-G30-1.0.1.nbt` for the six single-selector layouts. For a 1.1.1 build, use `PREVIOUS=/path/to/SportHUD-1.1.0.nbt` or `PREVIOUS=/path/to/SportHUD-1.0.2.nbt` to check all six layouts in both Start modes. To check the phone import, use Node 24 and a local checkout of the [official NBT Manager mobile app](https://github.com/NBTFoundry/mobile-app/tree/f75d83d5575636c34718590b6f3bb1b3cdc9e6f3) with its dependencies installed.

```sh
make check-phone PHONE=../mobile-app VERSION=1.1.0 SEQUENCE=4
```

## Build either edition

One Makefile builds both ARMv7 controllers and one shared renderer. Use your own QNX SDP 6.5 toolchain, the pinned display source and locally licensed firmware inputs. Keep the staging directory and target libraries private.

| Target | Output in `build/qnx` |
| --- | --- |
| `make manager` | `app` and `sport-hud` |
| `make standalone` | `libSportHUD.so`, `hud-check` and `sport-hud` |
| `make both` | Both controllers, the compatibility checker and one copy of the renderer |
| `make probe` | Optional Manager emulator harness, excluded from both packages |

### Prepare on the host

```sh
git clone https://github.com/ryseek/Supra-iDrive6-Android-Auto.git ../supra
python3 -m venv .venv
.venv/bin/python -m pip install Pillow==13.0.0
make prepare PYTHON=.venv/bin/python SUPRA=../supra \
    FONT=/path/to/BMWTARG.ttf SCREEN=/path/to/rootfs/lib/libscreen.so.1 \
    FRAMEWORK_DIR=/path/to/rootfs/opt/hmi/ID5/lib
```

Omit `FRAMEWORK_DIR` for Manager alone. Standalone uses `libAppFramework.A.so` and `libCoreFramework.A.so` from that directory and `libcrypto.so.2` beside `libscreen.so.1`. The crypto library provides SHA-256 for the read-only compatibility check. Those libraries are link inputs only.

Preparation exports the cluster sources from commit `677208b11b5cf64c9446bffa412dcadb91da8e8a`, applies the diagnostic patch to that temporary copy, generates the dial tables and stages the Makefile and source files in `build/qnx`. Prepare again after changing the native sources or Makefile. Move the old staging directory aside first. With ImageMagick 7 installed, `make previews` regenerates the six README images on the host.

### Compile in a QNX SDK shell

Run one target above from the repository root or the prepared directory. If the SDK is on a separate machine, transfer the staged directory there, run `make both` inside it and return the outputs to `build/qnx` on your host. The renderer is identical across editions. The two controllers have separate entry points and lifecycle rules. Build both files of each edition from the same revision.

### Package the standalone plugin

```sh
make package-standalone
```

This writes `dist/SportHUD-Standalone-1.1.1.zip` and a matching `.zip.sha256`. It needs neither a signing key nor a Manager checkout. The ZIP contains only the native plugin, renderer, resources, read-only library checker, installer, documentation and notices. See the [standalone guide](../standalone/README.md).

### Package a Manager development build

The private release key is kept outside the project. A package signed with your own RSA-3072 key cannot update an installation that trusts the original developer key. For isolated tests use your own key pair, restrict the private file to mode `0600` and write to a separate directory.

```sh
make package-manager MANAGER=../manager VERSION=1.1.1 SEQUENCE=5 \
    KEY=/private/path/test-key.pem PUBLIC_KEY=/private/path/test-public.pem OUT=build/test-packages
make check-package MANAGER=../manager PACKAGE=build/test-packages/SportHUD-1.1.1.nbt \
    PUBLIC_KEY=/private/path/test-public.pem COMPARE=build/qnx
```

The packager reads [the app declaration](../release/package.args) and [the shared settings](../src/settings.inc), adds only the renderer, notices, name and icon to the application assets, and runs Manager's verifier before publishing the local file. A fresh package gets a random package ID. Compare extracted executables when checking a rebuild. For future releases, increment both version and sequence, keep the same app ID and developer key, and attach the signed `.nbt` directly to the GitHub release.
