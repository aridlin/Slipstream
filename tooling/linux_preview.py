#!/usr/bin/env python3
"""Bundle an existing Linux playtest after make test-ghost and make test-room-lan."""
import hashlib
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile

from verify_preview import verify
from verify_assets import verify as scan_assets


def digest(path):
    with path.open("rb") as stream:
        return hashlib.sha256(stream.read()).hexdigest()


def bundle(parent):
    verify(Path("outputs/Slipstream-playtest"))
    rev = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    out = parent / ("Slipstream-0.95-" + rev[:7])
    out.mkdir()
    (out / "BUILD.txt").write_text(rev + "\n")
    (out / "Clips").mkdir()

    def copy(source, name=None, executable=False):
        dst = out / (name or source)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dst)
        dst.chmod(0o755 if executable else 0o644)

    copy("outputs/Slipstream-playtest", "Slipstream-playtest", True)
    copy("tooling/rooms/lan.py", "Lan.py", True)
    copy("tooling/rooms/index.php", "Relay/index.php")
    copy("tooling/preview.md", "START-HERE.md")
    for item in ["README.md", "MILESTONES.md", "tooling/preview.md",
                 "STORY-BUILD.md", "tooling/demo_assets.md", "tooling/rooms/README.md",
                 "tooling/telemetry/README.md",
                 "assets/Slipstream.png", *Path("docs").glob("*.png")]:
        copy(item)
    # The regular game still includes the optional avatar. Keep its notice
    # with that build only, so the preview guide has no stale asset links.
    guide = out / "README.md"
    guide.write_text("".join(line for line in guide.read_text().splitlines(True)
                             if "(assets/RUNNER.txt)" not in line))
    for pattern in ["*-LICENSE", "*.txt", "audio/*.txt", "band/*.txt"]:
        for item in Path("assets").glob(pattern):
            if item.name != "RUNNER.txt":
                copy(item)
    for stem in ["Flight-" + str(i) for i in range(1, 31)] + ["stunt"]:
        copy("work/cards/" + stem + ".slip", "Races/" + stem + ".slip")

    launchers = {
        "Run-Slipstream": '"$here/Slipstream-playtest"',
        "Race-Stunt": '"$here/Run-Slipstream.sh" --ghost "$here/Races/stunt.slip"',
        "Pilot": '"$here/Run-Slipstream.sh" --drill pilot',
        "Gunner": '"$here/Run-Slipstream.sh" --drill gunner',
    }
    for name, command in launchers.items():
        path = out / (name + ".sh")
        path.write_text("""#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$(readlink -f -- "$0")")" && pwd -P)
export SLIPSTREAM_DISABLE_UPDATES=1
export SLIPSTREAM_CLIP_DIR="${SLIPSTREAM_CLIP_DIR:-$here/Clips}"
exec """ + command + ' "$@"\n')
        path.chmod(0o755)
    for doc in ("README.md", "START-HERE.md", "MILESTONES.md"):
        for link in re.findall(r'\]\(([\w./-]+)\)', (out / doc).read_text()):
            if not (out / link).is_file():
                raise FileNotFoundError(f"{doc} links to missing file {link}")
    sums = "".join(f"{digest(p)}  {p.relative_to(out)}\n" for p in sorted(out.rglob("*")) if p.is_file())
    (out / "SHA256SUMS").write_text(sums)
    archive = parent / (out.name + "-Linux-x64.tar.gz")
    with tarfile.open(archive, "x:gz") as tar:
        tar.add(out, arcname=out.name)
    scan_assets(archive)
    (parent / "SHA256SUMS").write_text(f"{digest(archive)}  {archive.name}\n")
    print(archive)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Pass the destination directory.")
    bundle(Path(sys.argv[1]).resolve(strict=True))
