"""Host-only regression tests. No SDK, real signing key or firmware required."""

import hashlib
from pathlib import Path
import tempfile
import unittest

from tools import package


class PackagingTest(unittest.TestCase):
    def test_signed_settings_match_bridge(self):
        declarations = package.settings(package.ROOT / "src/settings.inc")
        self.assertEqual(len(declarations), 12)
        self.assertEqual(declarations[8], "--setting=palette|6WA colour calibration|off|off,show")
        self.assertEqual(declarations[6], "--setting=mode|Start mode|display|display,self-test,observe,clear")
        self.assertEqual(
            declarations[0],
            "--setting=layout|HUD layout|classic|classic,g-meter,output,warm-up,shift,m-view",
        )
        self.assertEqual(
            declarations[7], "--setting=transport|HUD profile|auto|auto,g30-video,f30-6wa,f30-6wb,f10-6wa,f10-6wb"
        )
        self.assertEqual(declarations[9:], [
            "--setting=wb_layout|6WB layout|nbt|nbt,classic",
            "--setting=wa_render|F30 6WA rendering|vector|vector,hybrid",
            "--setting=wa_fit|6WA fit|glass|glass,native",
        ])
        for field in declarations:
            _, _, default, choices = field.split("|")
            self.assertIn(default, choices.split(","))
            self.assertLessEqual(len(choices.split(",")), 6)

    def test_invalid_declarations_are_never_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "settings.inc"
            for bad in ["// empty", "OPT(bad)", "OPTION(a,b,c)", "OPTION(a,b|c,d,d)"]:
                with self.subTest(line=bad), self.assertRaises(ValueError):
                    source.write_text(bad)
                    package.settings(source)

    def test_excludes_build_inputs_and_probe(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp)
            for name in ("app", "probe", "art.hpp", "libscreen.so", "sport-hud"):
                (source / name).write_text(name)
            assets = source / "assets"
            package.stage_assets(source, assets)
            self.assertEqual(
                {p.name for p in assets.iterdir()}, {"sport-hud", "NOTICE.md", "LICENSE.md"}
            )
            renderer = assets / "sport-hud"
            self.assertEqual(renderer.read_text(), "sport-hud")
            self.assertTrue(renderer.stat().st_mode & 0o100)

    def test_rejects_exposed_keys(self):
        with tempfile.TemporaryDirectory() as tmp:
            key = Path(tmp) / "example"
            key.touch(mode=0o600)
            self.assertEqual(package.signing_key(key), key.resolve())
            key.chmod(0o644)
            with self.assertRaises(ValueError):
                package.signing_key(key)
        with tempfile.TemporaryDirectory(dir=package.ROOT) as tmp:
            key = Path(tmp) / "example"
            key.touch(mode=0o600)
            with self.assertRaises(ValueError):
                package.signing_key(key)

    def test_public_key_matches_release(self):
        release = package.ROOT / "release"
        checksums = dict(
            reversed(line.split()) for line in (release / "SHA256SUMS").read_text().splitlines()
        )
        name = "SportHUD-G30.pem"
        self.assertEqual(hashlib.sha256((release / name).read_bytes()).hexdigest(), checksums[name])
