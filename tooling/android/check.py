#!/usr/bin/env python3
"""Check both Android ABIs, native entry points and edition-specific assets."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZIP_STORED

ndk = Path(os.environ["ANDROID_NDK_HOME"])
reader = ndk / "toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
exports = {"libSDL2.so": "JNI_OnLoad", "libslipstream.so": "SDL_main"}
machines = {"arm64-v8a": "AArch64", "x86_64": "Advanced Micro Devices X86-64"}
story = sys.argv[2] != "slipstream"
if story:
    exports["librookfall.so"] = "ANativeActivity_onCreate"
if sys.argv[2] != "local" and Path(sys.argv[1]).stat().st_size > 32 * 1024**2:
    raise ValueError("The Android release exceeds the signed update feed limit")

with ZipFile(sys.argv[1]) as apk, tempfile.TemporaryDirectory() as work:
    if apk.testzip():
        raise ValueError("Corrupt APK")
    libs = {p for p in apk.namelist() if p.startswith("lib/") and p.endswith(".so")}
    if libs != {f"lib/{abi}/{name}" for abi in machines for name in exports}:
        raise ValueError("Unexpected native library set")
    music = [p for p in apk.infolist() if p.filename.startswith("assets/music-")]
    if bool(music) != story or any(entry.compress_type != ZIP_STORED for entry in music):
        raise ValueError("Only Rookfall packages may contain the uncompressed Rookfall tracks")
    assets = Path(__file__).resolve().parents[2] / "assets"
    for folder, index in (("audio", "SOUND-SOURCES.txt"), ("band", "BAND-SOURCES.txt")):
        for notice in (assets / folder).glob("*.txt"):
            name = index if notice.name == "SOURCES.txt" else notice.name
            if apk.read(f"assets/{name}") != notice.read_bytes():
                raise ValueError(f"Stale audio credits in {name}")
    dex = apk.read("classes.dex")
    if (b"/RookfallActivity;" in dex) != story:
        raise ValueError("Wrong activity set")
    if (b"/RookfallUpdate;" in dex) != (sys.argv[2] == "rookfall"):
        raise ValueError("Unexpected update client")
    if (b"/UpdateFile;" in dex) != (not story):
        raise ValueError("Unexpected Slipstream update provider")
    if not story:
        key = apk.read("assets/SlipstreamUpdate.der")
        if hashlib.sha256(key).hexdigest() != "7685ee33b0789a2fd8c4908a5fd28d3137746457c9f74d29364317b0c5628469":
            raise ValueError("Wrong Slipstream release public key")
    for abi, machine in machines.items():
        for lib, symbol in exports.items():
            binary = Path(work) / lib
            binary.write_bytes(apk.read(f"lib/{abi}/{lib}"))
            elf = subprocess.check_output([reader, "-W", "-h", "-l", "-d", "--dyn-syms", binary], text=True)
            if not re.search(r"Machine:\s+" + re.escape(machine), elf) or "libc++_shared.so" in elf:
                raise ValueError(f"{lib} must target {abi} and link the C++ runtime statically")
            if not re.search(r"GLOBAL\s+DEFAULT\s+\d+\s+" + symbol + "$", elf, re.M):
                raise ValueError(f"Missing export {symbol} in {lib}")
            loads = [int(line.split()[-1], 0) for line in elf.splitlines() if line.strip().startswith("LOAD ")]
            if not loads or min(loads) < 16384:
                raise ValueError(f"{lib} has a segment incompatible with 16 KiB pages")
    print("Verified ARM64 and x86_64 exports, 16 KiB ELF alignment, activities and audio assets")
