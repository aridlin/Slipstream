#!/usr/bin/env python3
"""Check the signed story payload, including symbols resolved at runtime by Android."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZIP_STORED

ndk = Path(os.environ["ANDROID_NDK_HOME"])
reader = ndk / "toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
exports = {
    "librookfall.so": "ANativeActivity_onCreate",
    "libSDL2.so": "JNI_OnLoad",
    "libslipstream.so": "SDL_main",
}

with ZipFile(sys.argv[1]) as apk, tempfile.TemporaryDirectory() as work:
    if apk.testzip():
        raise ValueError("Corrupt APK")
    libs = {p for p in apk.namelist() if p.startswith("lib/") and p.endswith(".so")}
    if libs != {"lib/arm64-v8a/" + name for name in exports}:
        raise ValueError("Unexpected native library set")
    music = [p for p in apk.infolist() if p.filename.startswith("assets/music-")]
    if not music or any(entry.compress_type != ZIP_STORED for entry in music):
        raise ValueError("Rookfall tracks must be stored uncompressed")
    for lib, symbol in exports.items():
        binary = Path(work) / lib
        binary.write_bytes(apk.read("lib/arm64-v8a/" + lib))
        elf = subprocess.check_output([reader, "-W", "-h", "-l", "-d", "--dyn-syms", binary], text=True)
        if not re.search(r"Machine:\s+AArch64", elf) or "libc++_shared.so" in elf:
            raise ValueError(f"{lib} must target ARM64 and link the C++ runtime statically")
        if not re.search(r"GLOBAL\s+DEFAULT\s+\d+\s+" + symbol + "$", elf, re.M):
            raise ValueError(f"Missing export {symbol} in {lib}")
        loads = [int(line.split()[-1], 0) for line in elf.splitlines() if line.strip().startswith("LOAD ")]
        if not loads or min(loads) < 16384:
            raise ValueError(f"{lib} has a segment incompatible with 16 KiB pages")
    print("Verified three ARM64 libraries, JNI and game entry points, 16 KiB ELF alignment and audio assets")
