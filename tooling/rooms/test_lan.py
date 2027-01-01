"""Private LAN storage checks. Run python3 -B tooling/rooms/test_lan.py."""
import contextlib
import errno
import os
from pathlib import Path
import socket
import stat
import sys
import tempfile
import time
from types import SimpleNamespace
import unittest
from unittest import mock

import lan
from test_rooms import Pilot, request


@contextlib.contextmanager
def local_host(root):
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    with lan.host("127.0.0.1", port, root, lan.ROOT / "index.php") as state:
        yield port, state


def room(port):
    a = Pilot(port, request(port, "S1 C C")[1])
    b = Pilot(port, request(port, "S1 J " + a.code)[1])
    return a, b


class HostStorage(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR"))
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()

    def test_require_verified_memory(self):
        if sys.platform != "linux":
            self.skipTest("Linux mount table")
        good = "1 0 0:7 / /dev/shm rw - tmpfs tmpfs rw\n"
        attrs = SimpleNamespace(st_mode=stat.S_IFDIR | 0o1777, st_uid=0, st_dev=os.makedev(0, 7))
        space = SimpleNamespace(f_flag=0, f_bavail=65536, f_frsize=4096, f_favail=4096)
        with mock.patch.object(Path, "lstat", return_value=attrs), mock.patch.object(os, "statvfs", return_value=space):
            for mount in ["", good.replace("tmpfs", "ext4"), good.replace("0:7", "0:8")]:
                with mock.patch("builtins.open", mock.mock_open(read_data=mount)):
                    self.assertIsNone(lan.ram_root())
            with mock.patch("builtins.open", mock.mock_open(read_data=good)):
                self.assertEqual(lan.ram_root(), Path("/dev/shm"))
                space.f_flag = os.ST_RDONLY
                self.assertIsNone(lan.ram_root())
                space.f_flag = 0
                space.f_bavail = 1
                self.assertIsNone(lan.ram_root())
                space.f_bavail = 65536
                attrs.st_mode = stat.S_IFDIR | 0o777
                self.assertIsNone(lan.ram_root())

    def test_mount_unavailable(self):
        for unavailable in ({"return_value": None}, {"side_effect": PermissionError()}):
            with mock.patch.object(lan, "ram_root", **unavailable), contextlib.ExitStack() as stack:
                self.assertEqual(lan.room_store(self.root, stack), self.root / "state")

    def test_allocation_failure_and_cleanup(self):
        memory = Path("/dev/shm")
        original = tempfile.TemporaryDirectory

        def allocate(*args, **kwargs):
            if kwargs.get("dir") == memory:
                raise OSError(errno.ENOSPC, "Simulated full temporary memory")
            return original(*args, **kwargs)

        with contextlib.ExitStack() as stack:
            stack.enter_context(mock.patch.object(lan, "ram_root", return_value=memory))
            stack.enter_context(mock.patch.object(tempfile, "TemporaryDirectory", side_effect=allocate))
            port, state = stack.enter_context(local_host(self.root))
            a, b = room(port)
            self.assertEqual(a.send()["phase"], "B")
            self.assertEqual(state.parent.parent, self.root)
            self.assertEqual(state.name, "state")
            self.assertEqual(stat.S_IMODE(state.stat().st_mode), 0o700)
            self.assertTrue(any(state.glob("flights-*.php")))
        self.assertFalse(state.exists())

    def test_simultaneous_rooms_and_host_isolation(self):
        with local_host(self.root) as (port, state):
            a, b = room(port)
            c, d = room(port)
            self.assertNotEqual(a.code, c.code)
            self.assertEqual(stat.S_IMODE(state.stat().st_mode), 0o700)
            www = next(self.root.glob(".slipstream-*/www"))
            self.assertNotIn(www.resolve(), state.resolve().parents)
            with local_host(self.root) as (other, second):
                self.assertNotEqual(state, second)
                request(other, "S1 J " + a.code, 404)
                self.assertEqual(a.send()["phase"], "B")
            self.assertFalse(second.exists())
            time.sleep(3.05)
            self.assertEqual(a.send("F")["winner"], 0)
            self.assertEqual(d.send()["phase"], "G")
            self.assertEqual(d.send("F")["winner"], 1)
            self.assertEqual(c.send()["winner"], 1)
            self.assertEqual(b.send()["winner"], 0)
        self.assertFalse(state.exists())
        self.assertFalse(list(self.root.iterdir()))

    def test_occupied_launcher_store(self):
        try:
            if lan.ram_root() is None:
                self.skipTest("No private memory store available")
        except OSError:
            self.skipTest("Cannot check memory store")
        import fcntl
        with local_host(self.root) as (port, state):
            self.assertEqual(state.parent, Path("/dev/shm"))
            a, b = room(port)
            old = next(self.root.glob(".slipstream-*")) / "state"
            old.mkdir(mode=0o700, exist_ok=True)
            # Pause the old shard, never the active relay, throughout takeoff.
            with (old / f"flights-{int(a.code) % 64}.php.lock").open("a") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                self.assertEqual(a.send()["phase"], "B")
                time.sleep(3.05)
                self.assertEqual(a.send(pose="wing")["phase"], "G")
                self.assertEqual(b.send()["pose"], "wing")
                self.assertFalse(list(old.glob("*.php")))


if __name__ == "__main__":
    unittest.main()
