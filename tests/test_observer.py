"""Replay redacted QNX text, offline. Never inspect the host process list."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "tools/observe-hud.sh"


class ObserverTest(unittest.TestCase):
    def test_only_screen_two_and_kombi_tcp(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            script = SCRIPT.read_text().replace("/dev/screen/", "./screen/")
            sockstat = folder / "sockstat"
            sockstat.write_text("""#!/bin/sh
echo 'USER NODE:CMD PID FD PROTO LOCAL ADDRESS FOREIGN ADDRESS'
echo 'root factory 91 5 tcp4 local 160.48.199.96.30502'
echo 'root app 92 6 tcp4 local 160.48.199.96:30503'
echo 'root private 93 7 tcp4 local 160.48.199.97.30502'
echo 'root other 94 8 udp4 local 160.48.199.96.30502'
""")
            sockstat.chmod(0o700)
            base = folder / "screen"
            (base / "0").mkdir(parents=True)
            (base / "0/dpy-2").write_text("scene = win-12\nwindows = win-12, win-13\n")
            for pid, win, display in [(91, 12, 2), (92, 13, 2), (93, 14, 1)]:
                window = base / str(pid) / f"win-{win}"
                window.mkdir(parents=True)
                (window / window.name).write_text(
                    f"display id = {display}\nid string = {1056 if pid == 91 else 55}\n"
                )
            env = dict(os.environ, PATH=f"{work}:/bin:/usr/bin")
            result = subprocess.run(
                ["sh", "-s", "1"],
                input=script,
                capture_output=True,
                text=True,
                cwd=work,
                env=env,
                check=True,
                timeout=5,
            )
            self.assertEqual(
                result.stdout.splitlines(),
                [
                    "sample=1",
                    "socket=Guidance pid=91 command=factory fd=5",
                    "socket=DisplaySink pid=92 command=app fd=6",
                    "window=win-12 pid=91 type=factory",
                    "window=win-13 pid=92 type=other",
                ],
            )

    def test_rejects_unbounded_sampling(self):
        for value in ["-1", "0", "181", "forever"]:
            self.assertEqual(
                subprocess.run(["sh", SCRIPT, value], timeout=2).returncode, 2
            )
