#!/usr/bin/env python3
"""Exercise the room endpoint over loopback with two independent PHP workers."""
import concurrent.futures
import http.client
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time
import unittest


def request(port, body, expected=200, method="POST"):
    c = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
    try:
        c.request(method, "/slipstream/rooms/", body, {"Content-Type": "text/plain"})
        r = c.getresponse()
        text = r.read().decode("ascii")
        if expected is not None:
            assert r.status == expected, (r.status, text)
        assert r.getheader("Cache-Control") == "no-store"
        assert r.getheader("Access-Control-Allow-Origin") == "*"
        return r.status, text.split()
    finally:
        c.close()


def server(www, private):
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    process = subprocess.Popen(
        ["php", "-S", f"127.0.0.1:{port}", "-t", str(www)],
        env=dict(os.environ, SLIPSTREAM_ROOM_DIR=str(private)),
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            try:
                request(port, "", 204, "OPTIONS")
                return port, process
            except ConnectionRefusedError:
                time.sleep(.025)
        raise RuntimeError("The test PHP worker did not start")
    except BaseException:
        stop(process)
        raise


def stop(process):
    process.terminate()
    process.wait(timeout=4)


class Pilot:
    def __init__(self, port, welcome):
        magic, self.code, self.token, self.seat, self.mode, self.seed = welcome
        assert magic == "S1" and self.seat in ("0", "1") and 0 < int(self.seed) < 2**32
        assert self.code.isdigit() and len(self.code) == 6 and len(self.token) == 32
        self.port = port
        self.seq = 0

    def send(self, action="P", *, stage_round=1, scrap=0, revived=0, pose="-", seq=None, suit=None):
        if seq is None:
            self.seq += 1
            seq = self.seq
        msg = f"S1 P {self.code} {self.token} {seq} {stage_round} {action} {scrap} {revived} {pose}"
        if suit is not None:
            msg += f" {suit}"
        _, reply = request(self.port, msg)
        assert reply[:2] == ["S1", str(seq)] and len(reply) == 21 and reply[19] == 'SUIT1', reply
        self.peer_suit = int(reply[20])
        names = "round stage phase ms winner down ready s0 s1 r0 r1 cost0 cost1 scrap pose age accepted".split()
        return {k: v if k in ("phase", "pose") else int(v) for k, v in zip(names, reply[2:])}

    def leave(self):
        assert request(self.port, f"S1 L {self.code} {self.token}")[1] == ["S1", "OK"]


class Rooms(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR"))
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.private = self.root / "private"
        self.www = self.root / "www"
        endpoint = self.www / "slipstream" / "rooms"
        endpoint.mkdir(parents=True)
        shutil.copyfile(Path(__file__).with_name("index.php"), endpoint / "index.php")
        self.ports = []
        for _ in range(2):
            port, process = server(self.www, self.private)
            self.addCleanup(stop, process)
            self.ports.append(port)
        self.a, self.b = self.ports

    def test_distance_boards(self):
        day = int(time.time() // 86400)
        def record(port, d=0, route=0, m=0):
            return request(port, f"D1 {d} {route} {m} {m * 60}")[1]
        self.assertEqual(record(self.a), ["D1", "0"])
        self.assertEqual(record(self.a, m=612), ["D1", "612"])
        self.assertEqual(record(self.b, m=18), ["D1", "612"])
        self.assertEqual(record(self.b, route=2), ["D1", "0"])
        self.assertEqual(record(self.b, route=3, m=720), ["D1", "720"])
        self.assertEqual(record(self.a, route=6), ["D1", "0"])
        self.assertEqual(record(self.a, route=8), ["D1", "0"])
        self.assertEqual(record(self.a, day, 1, 200), ["D1", "200"])
        self.assertEqual(record(self.b, day - 1, 1), ["D1", "0"])
        self.assertEqual(record(self.b, day, 1), ["D1", "200"])
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            list(pool.map(lambda p: record(*p), [(self.a, 0, 0, 730), (self.b, 0, 0, 901)]))
        for values in ("0 0 -1 1", "0 0 9999 5", "0 0 51 0", "0 0 0 42", "0 9 2 400",
                       f"{day+1} 0 0 0", f"{day-2} 0 0 0", "0 1 4", "0 1 0 0 extra"):
            request(self.a, "D1 " + values, 400)
        self.assertEqual(record(self.a), ["D1", "901"])

    def host(self, mode):
        seat = Pilot(self.a, request(self.a, "S1 C " + mode)[1])
        self.assertEqual((seat.mode, seat.seat), (mode, "0"))
        self.assertEqual(seat.send()["phase"], "W")
        return seat

    def pair(self, mode="C"):
        host = self.host(mode)
        guest = Pilot(self.b, request(self.b, "S1 J " + host.code)[1])
        self.assertEqual((guest.code, guest.mode, guest.seat, guest.seed),
                         (host.code, mode, "1", host.seed))
        self.assertNotEqual(guest.token, host.token)
        return host, guest

    def age(self, host, field, value):
        # Move the clock for this idle test fixture, never through an HTTP
        # test hook. This keeps all thirty flights and the timeouts fast.
        for path in self.private.glob("flights-*.php"):
            guard, data = path.read_text().split("\n", 1)
            self.assertTrue(guard.startswith("<?php "))
            self.assertNotIn(host.token, data)
            shard = json.loads(data)
            if host.code in shard:
                shard[host.code][field] = value
                path.write_text(guard + "\n" + json.dumps(shard))
                return
        self.fail("Missing room")

    def test_suits_track_the_accepted_pose(self):
        for mode in ('C', 'R'):
            a, b = self.pair(mode)
            self.age(a, "until", 0)
            a.send(pose="first", suit=2)
            self.assertEqual(b.send(pose="second", suit=1)["pose"], "first")
            self.assertEqual(b.peer_suit, 2)
            a.send(pose="repeated", seq=a.seq, suit=3)
            self.assertEqual(a.peer_suit, 1)
            self.assertEqual(b.send()["pose"], "first")
            self.assertEqual(b.peer_suit, 2)
            a.send()
            self.assertEqual(a.peer_suit, 0)
            for bad in ("4", "-1", "3 0", "03", "1.5"):
                request(a.port, f"S1 P {a.code} {a.token} 400 1 P 0 0 - {bad}", 400)
            a.leave()

    def test_countdown_and_leave(self):
        a, b = self.pair()
        request(self.b, "S1 J " + a.code, 409)
        for seat in (a, b):
            s = seat.send("F", pose="ignore")
            self.assertEqual((s["round"], s["phase"], s["winner"], s["pose"]), (1, "B", -1, "-"))
            self.assertTrue(0 < s["ms"] <= 3000)
        time.sleep(3.05)
        s = b.send(pose="red_-1.5,2:0", scrap=7)
        self.assertEqual((s["phase"], s["ms"]), ("G", 0))
        s = a.send()
        self.assertEqual((s["pose"], s["scrap"]), ("red_-1.5,2:0", 7))
        b.leave()
        b.leave()
        self.assertEqual(a.send("F")["phase"], "X")
        self.age(a, "until", 0)
        request(self.a, "S1 J " + a.code, 404)

    def test_single_guest_and_simultaneous_finish(self):
        a = self.host("R")
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            results = list(pool.map(lambda p: request(p, "S1 J " + a.code, None), self.ports))
            self.assertEqual(sorted(status for status, _ in results), [200, 409])
            b = Pilot(self.b, next(text for status, text in results if status == 200))
            self.age(a, "until", 0)
            x, y = pool.map(lambda s: s.send("F"), (a, b))
            self.assertEqual(x["winner"], y["winner"])
            self.assertEqual((x["phase"], x["s0"] + x["s1"]), ("I", 1))
            self.assertEqual((y["phase"], y["s0"] + y["s1"]), ("I", 1))
        self.assertEqual(a.send("A")["ready"], 1)
        self.assertEqual(a.send("F", seq=a.seq - 1)["ready"], 1)
        s = b.send("A")
        self.assertEqual((s["phase"], s["round"], s["stage"], s["ready"]), ("B", 2, 2, 0))
        self.age(a, "until", 0)
        self.assertEqual(a.send("F", stage_round=1)["phase"], "G")
        s = b.send("F", stage_round=2)
        self.assertEqual((s["phase"], s["winner"], s["s0"] + s["s1"]), ("I", 1, 2))
        self.assertEqual(b.send("F", stage_round=2)["s1"], s["s1"])

    def test_pose_commit_and_heartbeat(self):
        a, b = self.pair()
        self.age(a, "until", 0)
        first = a.send(pose="ready")
        self.assertEqual(first["accepted"], a.seq)
        # Repeated and delayed polls do not replace committed cargo.
        self.assertEqual(a.send(pose="changed", seq=a.seq)["accepted"], first["accepted"])
        self.assertEqual(b.send()["pose"], "ready")
        self.age(a, "seen", [int(time.time() * 1000) - 3200, int(time.time() * 1000)])
        self.assertGreaterEqual(b.send()["age"], 3000)
        self.assertEqual(b.send("F")["phase"], "I")
        self.assertEqual(a.send(pose="late")["accepted"], first["accepted"])
        self.assertEqual(b.send("A")["pose"], "ready")
        self.assertEqual(a.send("A")["accepted"], 0)
        self.age(a, "until", 0)
        self.assertEqual(a.send(pose="late", stage_round=1)["accepted"], 0)
        self.assertEqual(b.send(stage_round=2)["pose"], "-")
        self.assertEqual(a.send(stage_round=2, pose="fresh")["accepted"], a.seq)

    def test_revival_and_late_death(self):
        a, b = self.pair()
        self.age(a, "until", 0)
        self.assertEqual(b.send("D", pose="fall")["down"], 2)
        self.assertEqual(b.send("F")["phase"], "G")
        self.assertEqual(a.send("V", scrap=4)["down"], 2)
        s = a.send("V", scrap=5)
        self.assertEqual((s["r1"], s["cost0"], s["down"], s["pose"]), (1, 5, 0, "-"))
        s = a.send("V", scrap=5, seq=a.seq)
        self.assertEqual((s["cost0"], s["r1"]), (5, 1))
        s = b.send("D", pose="old")
        self.assertEqual((s["down"], s["scrap"]), (0, 0))
        self.assertEqual(a.send("V")["pose"], "-")
        b.send(revived=1, pose="back")
        self.assertEqual(a.send()["pose"], "back")
        self.assertEqual(b.send("D", revived=1)["down"], 2)
        s = a.send("V", scrap=7)
        self.assertEqual((s["r1"], s["cost0"]), (2, 10))
        a.send("D")
        s = b.send("V", revived=2, scrap=5)
        self.assertEqual((s["r0"], s["cost1"], s["down"]), (1, 5, 0))
        a.send("D", revived=1)
        s = b.send("F", revived=2)
        self.assertEqual((s["winner"], s["down"], s["s0"], s["s1"]), (1, 1, 0, 0))
        a.send("A")
        s = b.send("A")
        self.assertEqual((s["stage"], s["down"], s["r1"], s["cost0"], s["pose"]), (2, 0, 0, 0, "-"))

    def test_wipe_and_race(self):
        for mode in ("R", "C"):
            a, b = self.pair(mode)
            self.age(a, "until", 0)
            a.send("D")
            if mode == "R":
                self.assertEqual(b.send("V", scrap=99)["down"], 1)
            s = b.send("D")
            self.assertEqual((s["phase"], s["down"], s["winner"]), ("I", 3, -1))
            a.send("A")
            s = b.send("A")
            self.assertEqual((s["round"], s["stage"], s["s0"], s["s1"]), (2, 1, 0, 0))
            self.age(a, "until", 0)
            a.send("D", stage_round=2)
            s = b.send("F", stage_round=2)
            self.assertEqual((s["winner"], s["down"], s["s1"]), (1, 1, int(mode == "R")))

    def test_thirty_stages(self):
        for mode in ("C", "R"):
            a, b = self.pair(mode)
            for n in range(1, 31):
                self.age(a, "until", 0)
                if n in (1, 3, 7, 29, 30):
                    a.send("D", stage_round=n)
                s = b.send("F", stage_round=n)
                self.assertEqual((s["stage"], s["round"], s["winner"]), (n, n, 1))
                self.assertEqual(s["phase"], "E" if n == 30 else "I")
                self.assertEqual(s["s1"], n if mode == "R" else 0)
                self.assertEqual(s["down"], int(n in (1, 3, 7, 29, 30)))
                a.send("A", stage_round=n)
                s = b.send("A", stage_round=n)
            self.assertEqual((s["phase"], s["stage"], s["round"]), ("E", 30, 30))
            b.leave()
            self.assertEqual(a.send(stage_round=30)["phase"], "E")

    def test_timeouts(self):
        a = self.host("C")
        self.age(a, "seen", [1, 0])
        request(self.b, "S1 J " + a.code, 404)
        a, b = self.pair()
        self.age(a, "seen", [int(time.time() * 1000), 1])
        self.assertEqual(a.send()["phase"], "X")
        self.assertEqual(b.send()["phase"], "X")

    def test_sprint(self):
        a = self.host("S")
        # A legacy join must leave the seat available for a capable client.
        request(self.a, "S1 J " + a.code, 426)
        b = Pilot(self.b, request(self.b, "S1 J " + a.code + " S")[1])
        self.assertEqual((a.mode, b.mode, a.seed), ("S", "S", b.seed))
        for index, stage in enumerate((1, 3, 5), 1):
            self.age(a, "until", 0)
            s = a.send("F", stage_round=index)
            self.assertEqual((s["stage"], s["phase"], s["s0"], s["s1"]),
                             (stage, "E" if stage == 5 else "I", index, 0))
            self.assertEqual(b.send("F", stage_round=index)["winner"], 0)
            self.assertEqual(a.send("A", stage_round=index)["ready"], 1)
            duplicate = a.send("A", seq=a.seq, stage_round=index)
            self.assertEqual((duplicate["round"], duplicate["ready"]), (index, 1))
            next_heat = b.send("A", stage_round=index)
            self.assertEqual((next_heat["round"], next_heat["phase"], next_heat["ready"]),
                             (index + 1, "B", 0))
            self.assertTrue(0 < next_heat["ms"] <= 1500)
        self.assertEqual((next_heat["s0"], next_heat["s1"], next_heat["stage"]), (0, 0, 1))
        self.age(a, "until", 0)
        s = a.send("F", stage_round=3)
        self.assertEqual((s["phase"], s["s0"]), ("G", 0))
        a.send("D", stage_round=4)
        self.assertEqual(b.send("D", stage_round=4)["winner"], -1)
        self.assertEqual(a.send("A", stage_round=4)["ready"], 1)
        s = b.send("A", stage_round=4)
        self.assertEqual((s["round"], s["stage"], s["s0"]), (5, 1, 0))

    def test_sprint_departure(self):
        host = self.host("S")
        guest = Pilot(self.b, request(self.b, "S1 J " + host.code + " S")[1])
        for n in range(1, 4):
            self.age(host, "until", 0)
            guest.send("F", stage_round=n)
            if n < 3:
                host.send("A", stage_round=n)
                guest.send("A", stage_round=n)
        # Guest leaves immediately, even before the other seat sees E.
        guest.leave()
        recap = host.send("A", stage_round=3)
        self.assertEqual((recap["phase"], recap["s1"], recap["winner"]), ("X", 3, 1))

    def test_request_format(self):
        request(self.a, "", 405, "GET")
        for bad in ("S2 C R", "S1 J 12", "S1 C X", "S1 C", "S1 P", "S1 C R extra"):
            request(self.a, bad, 400)
        request(self.a, "x" * 513, 413)
        a, b = self.pair()
        self.age(a, "until", 0)
        self.assertEqual(a.send(pose="x" * 380, scrap=999999)["phase"], "G")
        self.assertEqual(b.send()["pose"], "x" * 380)
        for bad in ("2 1 Z 0 0 -", "2 1 P 1000000 0 -", "2 1 P 0 -1 -",
                    "2 1 D 0 1 two words", "2 1 P 0 0 " + "x" * 381):
            request(self.a, f"S1 P {a.code} {a.token} {bad}", 400)
        self.assertEqual(list(self.www.rglob("*.*")), [self.www / "slipstream/rooms/index.php"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
