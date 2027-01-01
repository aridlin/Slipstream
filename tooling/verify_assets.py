#!/usr/bin/env python3
"""Check unpacked builds, generated web sources, zip and tar releases for the standalone rig.

Run from any directory, including an asset-free checkout:
    python3 -B tooling/verify_assets.py outputs/Slipstream-playtest web/embed.cpp web/dist
The scanner uses known markers and runs without the original model.
"""
from pathlib import Path
import argparse
import tarfile
import zipfile


# Signature of the packed model inventoried in tooling/demo_assets.md. It is
# embedded verbatim on native and Wasm targets. Fail even for a partial copy.
RIG = bytes.fromhex("52 55 4e 31 2f 00 00 00 ab 01 00 00 60 06 00 00")
MARKERS = tuple(
    text.encode(codec)
    for text in ("soniic", "runnerRig", "drawRunnerTitle", "work/sonic-", "Unknown runner skeleton")
    for codec in ("ascii", "utf-16le")
)
OVERLAP = max(map(len, (RIG, *MARKERS))) - 1


def check_stream(name, stream):
    base = name.replace("\\", "/").rsplit("/", 1)[-1].lower()
    if base in ("runner.bin", "runner.txt"):
        raise ValueError(f"{name}: standalone asset or notice packaged")
    tail = b""
    while block := stream.read(1024 * 1024):
        data = tail + block
        if RIG in data:
            raise ValueError(f"{name}: packed standalone rig present")
        if any(marker in data for marker in MARKERS):
            raise ValueError(f"{name}: standalone command or model code present")
        if base.endswith((".cpp", ".inc", ".hpp")) and b"runner.bin" in data:
            raise ValueError(f"{name}: standalone model in generated source")
        tail = data[-OVERLAP:]


def verify(path):
    """Raise on leaked assets or an empty input. Return the number of files scanned."""
    path = Path(path)
    count = 0
    if path.is_symlink():
        raise ValueError(f"{path}: scan the actual build, not a symbolic link")
    if path.is_dir():
        for item in sorted(path.iterdir()):
            if item.is_dir() and not item.is_symlink() and not any(item.iterdir()):
                continue
            count += verify(item)
    elif not path.is_file() or not path.stat().st_size:
        raise ValueError(f"{path}: missing or empty artifact")
    elif path.suffix.lower() == ".zip":
        with zipfile.ZipFile(path) as package:
            for item in package.infolist():
                if not item.is_dir():
                    with package.open(item) as stream:
                        check_stream(item.filename, stream)
                    count += 1
    elif path.name.lower().endswith((".tar", ".tar.gz", ".tgz", ".tar.xz", ".tar.bz2")):
        with tarfile.open(path, "r:*") as package:
            for item in package:
                if item.isfile():
                    with package.extractfile(item) as stream:
                        check_stream(item.name, stream)
                    count += 1
    else:
        with path.open("rb") as stream:
            check_stream(str(path), stream)
        count = 1
    if not count:
        raise ValueError(f"{path}: no files scanned")
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("artifacts", type=Path, nargs="+")
    for artifact in parser.parse_args().artifacts:
        try:
            print(f"{artifact} passed standalone asset checks ({verify(artifact)} files)")
        except (ValueError, OSError, tarfile.TarError, zipfile.BadZipFile) as error:
            parser.exit(1, f"{error}\n")
