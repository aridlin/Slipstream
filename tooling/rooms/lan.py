#!/usr/bin/env python3
"""Opt-in LAN relay for the private Linux playtest. Requires Python 3 and PHP 8.1+ on the host."""
import argparse
import contextlib
import ipaddress
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent
PORT = 38609


def address(raw):
    try:
        ip = ipaddress.IPv4Address(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("Enter an IPv4 address.") from exc
    if str(ip) == "127.0.0.1" or any(ip in ipaddress.ip_network(block) for block in
                                     ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
        return str(ip)
    raise argparse.ArgumentTypeError("Use the host's private IPv4 address on your local network.")


@contextlib.contextmanager
def host(ip, port, root, source):
    php = shutil.which("php")
    if not php or subprocess.run([php, "-r", "exit(PHP_VERSION_ID < 80100 ? 1 : 0);"]).returncode:
        raise SystemExit("Install PHP 8.1 or later to host a room.")
    with tempfile.TemporaryDirectory(prefix=".slipstream-", dir=root) as scratch:
        www = Path(scratch) / "www"
        endpoint = www / "slipstream" / "rooms"
        endpoint.mkdir(parents=True)
        shutil.copyfile(source, endpoint / "index.php")
        server = subprocess.Popen([php, "-d", "display_errors=0", "-S", f"{ip}:{port}", "-t", str(www)],
                                  cwd=scratch, stderr=subprocess.DEVNULL,
                                  env=dict(os.environ, SLIPSTREAM_ROOM_DIR=str(Path(scratch) / "state")))
        try:
            for _ in range(50):
                if server.poll() is not None:
                    break
                try:
                    with socket.create_connection((ip, port), timeout=.15):
                        pass
                except OSError:
                    time.sleep(.05)
                    continue
                # A busy port must not silently connect to another service.
                time.sleep(.1)
                if server.poll() is None:
                    print(f"Hosting on {ip}. Keep this window open until the match ends.", flush=True)
                    yield
                    return
                break
            raise SystemExit(f"Could not host on {ip}. Check the address and whether port {port} is in use.")
        finally:
            if server.poll() is None:
                server.terminate()
            server.wait()


def main():
    parser = argparse.ArgumentParser(description="Play Slipstream on a trusted local network.")
    parser.add_argument("role", choices=["host", "join"])
    parser.add_argument("ip", type=address, help="host computer's private IPv4 address")
    parser.add_argument("--portrait", action="store_true", help="start in portrait orientation")
    args = parser.parse_args()
    relay = host(args.ip, PORT, ROOT, ROOT / "Relay" / "index.php") if args.role == "host" else contextlib.nullcontext()
    with relay:
        env = dict(os.environ, SLIPSTREAM_LAN_ROOM=f"{args.ip}:{PORT}")
        command = [str(ROOT / "Run-Slipstream.sh")]
        if args.portrait:
            command.append("--portrait")
        return subprocess.call(command, env=env, cwd=ROOT)


if __name__ == "__main__":
    raise SystemExit(main())
