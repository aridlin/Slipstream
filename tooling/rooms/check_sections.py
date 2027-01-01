"""Loopback-only co-op moving support test. No display or player profiles."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from test_rooms import server, stop


def main():
    subprocess.run(["make", "work/section_room"], check=True)
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
        root = Path(tmp).resolve()
        www = root / "www"
        endpoint = www / "slipstream" / "rooms"
        endpoint.mkdir(parents=True)
        shutil.copyfile(Path(__file__).with_name("index.php"), endpoint / "index.php")
        port, process = server(www, root / "state")
        try:
            subprocess.run(
                ["work/section_room", str(port)], check=True, timeout=140,
                env=dict(os.environ, NO_PROXY="127.0.0.1", no_proxy="127.0.0.1"),
            )
        finally:
            stop(process)


if __name__ == "__main__":
    main()
