"""Make a signed standalone Slipstream release manifest for GitHub.

Usage: python3 tooling/sign_update.py DIRECTORY PATH_TO_OFFLINE_KEY
Upload update-v1.bin and the three raw binaries to the matching vX.Y.Z tag.
The zipped packages are for initial installs and contain credits and guides.
"""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ("Slipstream-Linux-x64", "Slipstream-Windows-x64.exe", "Slipstream-Android.apk")
LIMIT = 32 * 1024 * 1024


def payload(folder, version):
    if not re.fullmatch(r"[0-9]{1,4}(\.[0-9]{1,4}){2}", version):
        raise ValueError("Invalid version")
    records = []
    for name in ASSETS:
        asset = folder / name
        size = asset.stat().st_size
        if not 0 < size <= LIMIT:
            raise ValueError(f"{name} outside the updater size limit")
        records.append(f"{name} {size} {hashlib.sha256(asset.read_bytes()).hexdigest()}")
    rows = ("\n".join(records) + "\n").encode("ascii")
    revision = hashlib.sha256(rows).hexdigest()[:12]
    return f"SLIPSTREAM-UPDATE-1\n{version}\nnative-{revision}\n".encode("ascii") + rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("signing_key", type=Path)
    args = parser.parse_args()
    version = ET.parse(ROOT / "tooling/android/standalone/AndroidManifest.xml").getroot().attrib[
        "{http://schemas.android.com/apk/res/android}versionName"]
    data = payload(args.folder, version)
    header = (ROOT / "src/update_key.hpp").read_text()
    pub = re.search(r"-----BEGIN PUBLIC KEY-----.*?-----END PUBLIC KEY-----", header, re.S)
    if pub is None:
        parser.error("Missing desktop public key")
    if args.signing_key.resolve().is_relative_to(args.folder.resolve()):
        parser.error("Keep the private key outside the release folder")
    signature = subprocess.check_output(
        ["openssl", "dgst", "-sha256", "-sign", str(args.signing_key)], input=data)
    if len(signature) != 384:
        parser.error("Expected a 3072-bit signing key")
    with tempfile.TemporaryDirectory() as work:
        key, sig = Path(work) / "public.pem", Path(work) / "signature.bin"
        key.write_text(pub[0] + "\n")
        sig.write_bytes(signature)
        subprocess.run(["openssl", "dgst", "-sha256", "-verify", str(key),
                        "-signature", str(sig)], input=data, check=True)
    target = args.folder / "update-v1.bin"
    staging = target.with_suffix(".tmp")
    staging.write_bytes(data + signature)
    staging.replace(target)
    print(data.decode("ascii"), end="")


if __name__ == "__main__":
    main()
