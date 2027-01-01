# Building Sport HUD

Run commands from the repository root. The host tests work on macOS and Linux with Make, a C++11 compiler and Python 3.10 or later.

```sh
make test
```

This compiles the Manager controller and tests the 6WA vector and hybrid renderers, 6WB bitmap codec, polygon overlays and MOST handshake, read-only probes, camera and ownership checks, pause and recovery deadlines, car data, six-layout selection, independent temperature expiry, HUD handoff, passive diagnostics and package contents. A fresh checkout needs no car, private keys or firmware for these tests.

## Verify a Manager package

The [1.1.10 prerelease](https://github.com/ryseek/sport-hud/releases/tag/v1.1.10)
uses sequence 25. The previous public prerelease, 1.1.9, used sequence 21.
Keep the existing app ID and developer key for updates.

The reference verifier is [NBT Manager v0.48.0](https://github.com/NBTFoundry/manager/tree/v0.48.0). Install OpenSSL development headers, zlib, zstd, Python and a C/C++ toolchain first. Manager pins zstd as a submodule. The following uses HTTPS for that checkout.

```sh
git clone --branch v0.48.0 --depth 1 https://github.com/NBTFoundry/manager.git ../manager
git -C ../manager -c submodule.third_party/zstd.url=https://github.com/facebook/zstd.git submodule update --init third_party/zstd
make -C ../manager build/nbt-verify
mkdir -p dist
```

By default, `make package-manager` writes `dist/SportHUD-1.1.10.nbt`.
Place the signed sequence 25 package there. The first command checks
the signature, bridge capabilities, default settings and extracted files.
The optional upgrade check uses the [1.1.9 package](https://github.com/ryseek/sport-hud/releases/tag/v1.1.9)
and exercises six layouts across three start modes.

```sh
make check-package MANAGER=../manager
make check-package MANAGER=../manager PREVIOUS=dist/SportHUD-1.1.9.nbt
```

The upgrade check from 1.1.9 verifies that the retired `bitmap` choice
resets to `vector` with `glass` fit. Use `PACKAGE=/path/to/package.nbt`
to verify a signed file outside the default output directory.

For older updates, use `PREVIOUS=/path/to/SportHUD-G30-1.0.0.nbt` to check the
18 original layout and gauge combinations, `SportHUD-G30-1.0.1.nbt` for six
single-selector layouts, or `SportHUD-1.1.1.nbt` for the two earlier start modes.
To check the phone import, use Node 24 and a local checkout of the
[official NBT Manager mobile app](https://github.com/NBTFoundry/mobile-app/tree/f75d83d5575636c34718590b6f3bb1b3cdc9e6f3)
with its dependencies installed.

```sh
make check-phone PHONE=../mobile-app
```

## Build the NBT Manager app

The controller (`app`) and renderer (`sport-hud`) target ARMv7, QNX SDP
6.5 and NBT Evo. The optional `probe` is a test harness and is excluded
from the package. Keep firmware, libraries, fonts and staged code private.

### Prepare on the host

```sh
git clone https://github.com/ryseek/Supra-iDrive6-Android-Auto.git ../supra
python3 -m venv .venv
.venv/bin/python -m pip install Pillow==13.0.0
make prepare PYTHON=.venv/bin/python SUPRA=../supra \
    FONT=/path/to/BMWTARG.ttf SCREEN=/path/to/rootfs/lib/libscreen.so.1
```

Preparation exports the cluster sources from commit `677208b11b5cf64c9446bffa412dcadb91da8e8a`, applies the sink diagnostics and local Guidance port patch to that temporary copy, generates the dial tables and stages the Makefile and source files in `build/qnx`. Prepare again after changing the native sources or Makefile. Move the old staging directory aside first. With ImageMagick 7 installed, `make previews` regenerates the six README images on the host.

### Compile in a QNX SDK shell

Run `make manager` to build both executables from the same revision.
For an SDK on a separate machine, transfer the staged directory there,
run `make manager` inside it and return both outputs to `build/qnx`.
Use `make probe` only for emulator testing.

### Package a Manager development build

The private release key is kept outside the project. A package signed with your own RSA-3072 key cannot update an installation that trusts the original developer key. For isolated tests use your own key pair, restrict the private file to mode `0600` and write to a separate directory.

```sh
make package-manager MANAGER=../manager VERSION=1.1.10 SEQUENCE=25 \
    KEY=/private/path/test-key.pem PUBLIC_KEY=/private/path/test-public.pem OUT=build/test-packages
make check-package MANAGER=../manager PACKAGE=build/test-packages/SportHUD-1.1.10.nbt \
    PUBLIC_KEY=/private/path/test-public.pem COMPARE=build/qnx
```

Use `make check-phone PHONE=../mobile-app` with the new package in `dist`. The universal build includes a HUD profile selector and requests MOST read and send access. Check the signed display functions in [package.args](../release/package.args). The 6WB profiles use polygon operations on 82/00 and 82/02.

The packager reads [the app declaration](../release/package.args) and [the shared settings](../src/settings.inc), adds only the renderer, notices, name and icon to the application assets, and runs Manager's verifier before publishing the local file. A fresh package gets a random package ID. Compare extracted executables when checking a rebuild. For future releases, increment both version and sequence, keep the same app ID and developer key, and attach the signed `.nbt` directly to the GitHub release.
