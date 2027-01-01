"""Launch a private loopback room for the native two-player integration test."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
from test_rooms import server, stop


def main():
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
        root = Path(tmp).resolve()
        www = root / "www"
        endpoint = www / "slipstream" / "rooms"
        endpoint.mkdir(parents=True)
        shutil.copyfile(Path(__file__).with_name("index.php"), endpoint / "index.php")
        port, process = server(www, root / "state")
        try:
            url = f"http://127.0.0.1:{port}/slipstream/rooms/"
            subprocess.run(["make", "work/rooms", "TEST_ROOM_URL=" + url], check=True)
            subprocess.run(["work/rooms"], check=True, timeout=100)
        finally:
            stop(process)


if __name__ == "__main__":
    main()
