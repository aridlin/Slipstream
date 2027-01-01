#!/usr/bin/env python3
"""Check unpacked builds, generated web sources, zip and tar releases for the standalone rig.

Run from any directory, including an asset-free checkout:
    python3 -B tooling/verify_assets.py outputs/Slipstream-playtest web/embed.cpp web/dist
Add --demo to exclude the pending artwork listed in demo_assets.md as well.
The scanner uses known markers and runs without the original files.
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
# Match part of the actual compressed payload, not a common PNG header.
# These 24-byte fragments start at IDAT + 8 or offset 44 for the packed model.
EXCLUDED_ART = {
    "press.png": bytes.fromhex("314e03410c459f2d172ebd1c008d56141c02a145da0b5070"),
    "slipstream.png": bytes.fromhex("07982445d9ffaf26ef6cce97392e01071c591441820a0a2a"),
    "aurelia.xz": bytes.fromhex("799e96aac71db04853f0750d45a640bf822220cbc6390924"),
    "rookfall.png": bytes.fromhex("0992ebbab575eb7522d425bb032e1aeda20376a3fc7bbf77"),
}
OVERLAP = max(map(len, (RIG, *MARKERS, *EXCLUDED_ART.values(), *EXCLUDED_ART))) - 1


def check_stream(name, stream, *, demo=False):
    base = name.replace("\\", "/").rsplit("/", 1)[-1].lower()
    if base in ("runner.bin", "runner.txt"):
        raise ValueError(f"{name}: standalone asset or notice packaged")
    if demo and base in EXCLUDED_ART:
        raise ValueError(f"{name}: excluded artwork packaged")
    source = base.endswith((".cpp", ".inc", ".hpp", ".c", ".h", ".cc"))
    tail = b""
    while block := stream.read(1024 * 1024):
        data = tail + block
        if RIG in data:
            raise ValueError(f"{name}: packed standalone rig present")
        if any(marker in data for marker in MARKERS):
            raise ValueError(f"{name}: standalone command or model code present")
        if base.endswith((".cpp", ".inc", ".hpp")) and b"runner.bin" in data:
            raise ValueError(f"{name}: standalone model in generated source")
        if demo:
            lower = data.lower() if source else b""
            for filename, signature in EXCLUDED_ART.items():
                if signature in data or filename.encode() in lower:
                    raise ValueError(f"{name}: excluded artwork {filename} present")
        tail = data[-OVERLAP:]


def verify(path, *, demo=False):
    """Raise on leaked assets or an empty input. Return the number of files scanned."""
    path = Path(path)
    count = 0
    if path.is_symlink():
        raise ValueError(f"{path}: scan the actual build, not a symbolic link")
    if path.is_dir():
        for item in sorted(path.iterdir()):
            if item.is_dir() and not item.is_symlink() and not any(item.iterdir()):
                continue
            count += verify(item, demo=demo)
    elif not path.is_file() or not path.stat().st_size:
        raise ValueError(f"{path}: missing or empty artifact")
    elif path.suffix.lower() == ".zip":
        with zipfile.ZipFile(path) as package:
            for item in package.infolist():
                if not item.is_dir():
                    with package.open(item) as stream:
                        check_stream(item.filename, stream, demo=demo)
                    count += 1
    elif path.name.lower().endswith((".tar", ".tar.gz", ".tgz", ".tar.xz", ".tar.bz2")):
        with tarfile.open(path, "r:*") as package:
            for item in package:
                if item.isfile():
                    with package.extractfile(item) as stream:
                        check_stream(item.name, stream, demo=demo)
                    count += 1
    else:
        with path.open("rb") as stream:
            check_stream(str(path), stream, demo=demo)
        count = 1
    if not count:
        raise ValueError(f"{path}: no files scanned")
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("artifacts", type=Path, nargs="+")
    parser.add_argument("--demo", action="store_true", help="reject uncleared art in addition to the standalone runner")
    args = parser.parse_args()
    scope = "demo" if args.demo else "standalone"
    for artifact in args.artifacts:
        try:
            print(f"{artifact} passed {scope} asset checks ({verify(artifact, demo=args.demo)} files)")
        except (ValueError, OSError, tarfile.TarError, zipfile.BadZipFile) as error:
            parser.exit(1, f"{error}\n")
