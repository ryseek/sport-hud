"""Start the host controller with Manager descriptors and a fake renderer."""

from contextlib import contextmanager
import fcntl
import os
from pathlib import Path
import signal
import socket
import tempfile
import time
import unittest

from tools import package


class AutoTest(unittest.TestCase):
    @contextmanager
    def controller(self, *, most=False, **options):
        app = package.ROOT / "build/host-app"
        if not app.exists():
            self.skipTest("build the controller with make test")
        host, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        with host, child, tempfile.TemporaryDirectory() as work, tempfile.TemporaryFile() as log:
            root = Path(work)
            settings = root / "settings"
            values = [
                item.split("=", 1)[1].split("|")
                for item in package.settings(package.ROOT / "src/settings.inc")
            ]

            def configure(**changes):
                options.update(changes)
                pending = root / "pending"
                pending.write_text(
                    "NBTVALUES1\n" + "".join(
                        f"{key}={options.get(key, value)}\n" for key, _, value, _ in values
                    )
                )
                pending.replace(settings)

            configure()
            helper = root / "sport-hud"
            # Remain alive until the controller signals a voluntary release.
            helper.write_text(
                "#!/bin/sh\ntrap 'exit 0' TERM\necho \"helper $1\"\n"
                "i=0\nwhile [ $i -lt 100 ]; do sleep 0.1; i=$((i+1)); done\nexit 1\n"
            )
            helper.chmod(0o700)
            env = dict(
                NBT_CDS_DIR=work,
                NBT_LAUNCH="user",
                NBT_SETTINGS_FILE=str(settings),
                NBT_ASSETS_DIR=work,
            )
            fd = 6 if most else 19
            env["NBT_MOST_FD" if most else "NBT_TAP_FD"] = str(fd)
            with tempfile.TemporaryFile() as lease, open(os.devnull, "wb") as heartbeat:
                files = {1: log, 2: log, 3: heartbeat, 4: lease, fd: child}
                actions = [
                    (os.POSIX_SPAWN_DUP2, fcntl.fcntl(f, fcntl.F_DUPFD_CLOEXEC, 30), dest)
                    for dest, f in files.items()
                ]
                try:
                    pid = os.posix_spawn(
                        str(app),
                        ["app", "--ready-fd", "3", "--lease-fd", "4"],
                        env,
                        file_actions=actions,
                    )
                finally:
                    for _, handle, _ in actions:
                        os.close(handle)
                try:
                    yield host, root, log, configure, pid
                finally:
                    os.kill(pid, signal.SIGTERM)
                    os.waitpid(pid, 0)

    def wait_for(self, root, log, message, guidance=0):
        signals = {
            "driving.gear": 3,
            "sensors.PDCStatus": 2,
            "engine.RPMSpeed": 709,
            "navigation.guidanceStatus": guidance,
            "driving.speedActual": 0,
        }
        for _ in range(60):
            serial = time.monotonic_ns()
            for prop, value in signals.items():
                sample = root / "sample"
                sample.write_text('%d {"%s":%d}\n' % (serial, prop.split(".")[1], value))
                sample.replace(root / ("nbt-bridge1-cds-" + prop))
            output = os.pread(log.fileno(), 16384, 0).decode()
            if message in output:
                return output
            time.sleep(0.1)
        self.fail(f"Timed out waiting for {message!r}\n{output}")

    def test_video_in_park(self):
        # Auto used to require MOST and reject PDC 2 before identifying the display.
        with self.controller() as (host, root, log, _, _):
            host.send(bytes([1, 0x81, 1, 1]))
            # Synthetic B009 OfferService on rule 1, with a matching TCP endpoint.
            host.send(
                bytes.fromhex(
                    "01820100 a030c760 771a ffff8100 00000030 00000001 01010200"
                    " c0000000 00000010 01000010 b0090001 01000003 00000000"
                    " 0000000c 00090400 a030c760 00067727"
                )
            )
            output = self.wait_for(root, log, "helper --supervise")
            self.assertIn("HUD_AUTO selected=video evidence=B009", output)

    def test_cold_clear_never_claims_most(self):
        with self.controller(most=True, transport="f30-6wa", wa_render="hybrid", mode="clear") as run:
            host, root, log, _, _ = run
            output = self.wait_for(root, log, "Select display to start", guidance=1)
            self.assertNotIn("helper ", output)
            self.assertNotIn("Connecting to HUD", output)
            host.setblocking(False)
            with self.assertRaises(BlockingIOError):
                host.recv(4096)

    def test_live_release_before_manager_stop(self):
        cases = [
            ("hybrid", {"mode": "clear"}),
            ("hybrid", {"wa_render": "vector"}),
            ("vector", {"wa_render": "hybrid"}),
            ("hybrid", {"wa_fit": "native"}),
            ("vector", {"wa_fit": "native"}),
        ]
        for rendering, change in cases:
            with self.subTest(rendering=rendering, change=change), self.controller(
                most=True, transport="f30-6wa", wa_render=rendering
            ) as (_, root, log, configure, _):
                self.wait_for(root, log, "helper --most")
                configure(**change)
                output = self.wait_for(root, log, "HUD released")
                self.assertIn("Releasing HUD", output)
                self.assertIn("intervention=0", output)
                self.assertEqual(output.count("helper --most"), 1)

    def test_clear_yields_to_guidance(self):
        with self.controller(most=True, transport="f30-6wa") as (_, root, log, configure, pid):
            self.wait_for(root, log, "helper --most")
            # Make guidance and clear visible together on the next settings poll.
            os.kill(pid, signal.SIGSTOP)
            try:
                self.assertTrue(os.WIFSTOPPED(os.waitpid(pid, os.WUNTRACED)[1]))
                configure(mode="clear")
                sample = root / "nbt-bridge1-cds-navigation.guidanceStatus"
                sample.write_text('%d {"guidanceStatus":1}\n' % time.monotonic_ns())
                time.sleep(0.55)
            finally:
                os.kill(pid, signal.SIGCONT)
            output = self.wait_for(root, log, "HUD handed off", guidance=1)
            self.assertIn("intervention=6", output)  # Uncertain, relinquish without clearing.
            self.assertNotIn("HUD released", output)
