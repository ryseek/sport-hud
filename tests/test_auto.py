"""Start the host controller with a stock Manager tap and a fake renderer."""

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
    def test_video_in_park(self):
        # Auto used to require MOST and reject PDC 2 before identifying the display.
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
            settings.write_text(
                "NBTVALUES1\n" + "".join(f"{key}={value}\n" for key, _, value, _ in values)
            )
            helper = root / "sport-hud"
            helper.write_text('#!/bin/sh\necho "helper $1"\nexit 1\n')
            helper.chmod(0o700)
            env = dict(
                NBT_CDS_DIR=work,
                NBT_LAUNCH="user",
                NBT_SETTINGS_FILE=str(settings),
                NBT_ASSETS_DIR=work,
                NBT_TAP_FD="19",
            )
            with tempfile.TemporaryFile() as lease, open(os.devnull, "wb") as heartbeat:
                files = {1: log, 2: log, 3: heartbeat, 4: lease, 19: child}
                actions = [
                    (os.POSIX_SPAWN_DUP2, fcntl.fcntl(f, fcntl.F_DUPFD_CLOEXEC, 30), fd)
                    for fd, f in files.items()
                ]
                try:
                    pid = os.posix_spawn(
                        str(app),
                        ["app", "--ready-fd", "3", "--lease-fd", "4"],
                        env,
                        file_actions=actions,
                    )
                finally:
                    for _, fd, _ in actions:
                        os.close(fd)
                try:
                    host.send(bytes([1, 0x81, 1, 1]))
                    # Synthetic B009 OfferService on rule 1, with a matching TCP endpoint.
                    host.send(
                        bytes.fromhex(
                            "01820100 a030c760 771a ffff8100 00000030 00000001 01010200"
                            " c0000000 00000010 01000010 b0090001 01000003 00000000"
                            " 0000000c 00090400 a030c760 00067727"
                        )
                    )
                    signals = {
                        "driving.gear": 3,
                        "sensors.PDCStatus": 2,
                        "engine.RPMSpeed": 709,
                        "navigation.guidanceStatus": 0,
                        "driving.speedActual": 0,
                    }
                    for i in range(60):
                        for prop, value in signals.items():
                            sample = root / "sample"
                            sample.write_text('%d {"%s":%d}\n' % (i + 1, prop.split(".")[1], value))
                            sample.replace(root / ("nbt-bridge1-cds-" + prop))
                        if b"helper " in os.pread(log.fileno(), 8192, 0):
                            break
                        time.sleep(0.1)
                finally:
                    os.kill(pid, signal.SIGTERM)
                    os.waitpid(pid, 0)
            output = os.pread(log.fileno(), 8192, 0).decode()
            self.assertIn("HUD_AUTO selected=video evidence=B009", output)
            self.assertIn("helper --supervise", output)
