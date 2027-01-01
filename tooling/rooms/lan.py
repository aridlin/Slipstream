#!/usr/bin/env python3
"""Opt-in LAN relay for the private Linux playtest. Requires Python 3 and PHP 8.1+ on the host."""
import argparse
import contextlib
import ipaddress
import os
from pathlib import Path
import shutil
import socket
import stat
import sys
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


def ram_root():
    # Keep only live room shards in memory. PHP replaces one shard per
    # position update, and the single LAN worker blocks both pilots on I/O.
    if sys.platform != "linux":
        return None
    ram = Path("/dev/shm")
    st = ram.lstat()
    if not stat.S_ISDIR(st.st_mode) or st.st_uid != 0 or not (st.st_mode & stat.S_ISVTX):
        return None
    # A directory named /dev/shm may instead be on the system disk. Match
    # the mounted device to exclude hidden mounts at the same path.
    device = f"{os.major(st.st_dev)}:{os.minor(st.st_dev)}"
    with open("/proc/self/mountinfo", encoding="utf-8", errors="replace") as mounts:
        for line in mounts:
            mount, _, fs = line.partition(" - ")
            fields = mount.split()
            if len(fields) >= 6 and fields[2] == device and fields[4] == str(ram) and fs.startswith("tmpfs "):
                break
        else:
            return None
    # 64 room shards, rate limits and boards use at most ~11 MiB.
    space = os.statvfs(ram)
    if space.f_flag & os.ST_RDONLY or space.f_bavail * space.f_frsize < 32 * 1024**2 or space.f_favail < 256:
        return None
    return ram


def room_store(scratch, stack):
    try:
        ram = ram_root()
        if ram is not None:
            state = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix=".slipstream-", dir=ram)))
            info = state.lstat()
            if (stat.S_ISDIR(info.st_mode) and info.st_uid == os.geteuid()
                    and stat.S_IMODE(info.st_mode) == 0o700):
                return state
    except OSError:
        # Unavailable mount information, restricted runtime, quota or ENOSPC.
        pass
    return scratch / "state"


@contextlib.contextmanager
def host(ip, port, root, source):
    php = shutil.which("php")
    if not php or subprocess.run([php, "-r", "exit(PHP_VERSION_ID < 80100 ? 1 : 0);"]).returncode:
        raise SystemExit("Install PHP 8.1 or later to host a room.")
    with contextlib.ExitStack() as stack:
        scratch = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix=".slipstream-", dir=root)))
        state = room_store(scratch, stack)
        www = scratch / "www"
        endpoint = www / "slipstream" / "rooms"
        endpoint.mkdir(parents=True)
        shutil.copyfile(source, endpoint / "index.php")
        server = subprocess.Popen([php, "-d", "display_errors=0", "-S", f"{ip}:{port}", "-t", str(www)],
                                  cwd=scratch, stderr=subprocess.DEVNULL,
                                  env=dict(os.environ, SLIPSTREAM_ROOM_DIR=str(state)))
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
                    yield state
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
