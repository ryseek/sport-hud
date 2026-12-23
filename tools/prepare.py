"""Stage the QNX build with a pinned copy of the upstream G30 display code."""

import argparse
import io
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

from art import generate

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = "677208b11b5cf64c9446bffa412dcadb91da8e8a"
CLUSTER = "milestone-7/src/cluster/"
PARTS = (
    "video/native",
    "video/process.hpp",
    "video/supervisor.hpp",
    "video/supervisor.cpp",
    "video_settings.hpp",
    "profiles",
    "guidance/graph_template.hpp",
)


def stage_cluster(repo: Path, target: Path):
    # Archive from the Git object database, not the user's working tree.
    data = subprocess.check_output(
        ["git", "-C", repo, "archive", UPSTREAM, *(CLUSTER + part for part in PARTS)]
    )
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        for entry in archive:
            if not entry.isfile():
                continue
            path = Path(entry.name).relative_to("milestone-7")
            if ".." in path.parts or path.is_absolute():
                raise ValueError(f"Invalid source path {path}")
            dest = target / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            with archive.extractfile(entry) as source, dest.open("xb") as output:
                shutil.copyfileobj(source, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--supra", type=Path, required=True, help="Local Supra Git checkout")
    parser.add_argument("--font", type=Path, required=True, help="Local BMWTARG.ttf")
    parser.add_argument(
        "--screen", type=Path, required=True, help="ARM libscreen.so.1 from the target"
    )
    options = parser.parse_args()
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    output = build / "qnx"
    if output.exists():
        parser.error("Move the previous build/qnx aside before preparing a new build")
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        target = Path(tmp) / "qnx"
        stage_cluster(options.supra, target)
        # Preserve a rejected display notification as a distinct failure.
        # Apply only to the staged, pinned source, never the upstream checkout.
        subprocess.run(
            ["patch", "-p1", "-F", "0", "-i", ROOT / "tools/sink-diagnostics.patch"],
            cwd=target,
            check=True,
        )
        for folder in ("src", "renderer"):
            for path in (ROOT / folder).iterdir():
                if path.suffix in {".cpp", ".hpp", ".inc"}:
                    shutil.copyfile(path, target / path.name)
        shutil.copyfile(ROOT / "tests/probe.cpp", target / "probe.cpp")
        shutil.copyfile(ROOT / "tools/build-qnx.sh", target / "build.sh")
        shutil.copyfile(ROOT / "Makefile", target / "Makefile")
        (target / "lib").mkdir()
        shutil.copyfile(options.screen, target / "lib/libscreen.so")
        generate(target, options.font)
        target.rename(output)
    print(f"Prepared {output}. Keep its target library and generated tables local.")


if __name__ == "__main__":
    main()
