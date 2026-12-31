"""Verify the same liblzma release as the other Slipstream builds."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tarfile

sys.path.insert(0, os.environ["ROOT"] + "/tooling")
from win_deps import archives

url, sha = archives["xz"]
name = url.rsplit('/',1)[1]
archive = Path(os.environ.get("WEB_ARCHIVES", "../android/downloads")) / name
if not archive.is_file():
    archive = Path(name)
    if not archive.exists():
        subprocess.run(["curl", "--fail", "--location", "--proto", "=https", "--proto-redir", "=https",
                        "-o", str(archive), url], check=True)
if hashlib.sha256(archive.read_bytes()).hexdigest() != sha:
    raise ValueError(f'Bad checksum for {name}')
with tarfile.open(archive) as tar:
    tar.extractall(filter='data')
Path(name.split('.tar.')[0]).rename('xz')
