"""Two real Linux App processes on an isolated delayed loopback PHP relay.

The Python layer only forwards game traffic to the loopback worker. It never
logs request bodies or replies. Start with make test-room-network.
"""
from collections import Counter
import contextlib
import http.client
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from types import SimpleNamespace
from test_rooms import server, stop

LOOPBACK = "127.0.0.1"
ROUTE = "/slipstream/rooms/"
FIELDS = ("code seat round stage phase error retry live peerDown dead scrap shotgun sent received ack "
          "aim paid revived score0 score1 winner ticks shop result restored").split()


class Delay(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def do_POST(self):
        channel = self.server
        assert self.path == ROUTE
        data = self.rfile.read(int(self.headers["Content-Length"]))
        fields = data.split()
        action = fields[6] if fields[1] == b"P" else b"-"
        # Target the first poll actually carrying the transfer. A previous
        # poll may still be in flight when the pilot presses Throw.
        if action == b"P" and b":" in fields[9] and fields[9].split(b":", 2)[1] == b"1":
            action = b"throw"
        channel.count["attempts"] += 1
        time.sleep(channel.rng.uniform(.018, .075))
        if channel.mute:
            channel.count["blackout"] += 1
            return
        if channel.drop == action:
            channel.count["lost_request"] += 1
            channel.drop = None
            return
        with contextlib.closing(http.client.HTTPConnection(LOOPBACK, channel.port, timeout=4)) as backend:
            backend.request("POST", ROUTE, data, {"Content-Type": "text/plain"})
            response = backend.getresponse()
            reply = response.read()
        if channel.lose == action:
            channel.count["lost_reply"] += 1
            channel.lose = None
            return
        time.sleep(channel.rng.uniform(.018, .075))
        self.send_response(response.status)
        self.send_header("Content-Length", str(len(reply)))
        self.end_headers()
        try:
            self.wfile.write(reply)
        except (BrokenPipeError, ConnectionResetError):
            pass


class Pilot:
    def __init__(self, process, channel):
        self.p = process
        self.link = channel

    def send(self, command):
        self.p.stdin.write(command + "\n")
        self.p.stdin.flush()
        words = self.p.stdout.readline().split()
        assert len(words) == len(FIELDS), "Room pilot terminated"
        self.s = SimpleNamespace(**{key: value if key == "phase" else int(value)
                                    for key, value in zip(FIELDS, words)})
        return self.s


@contextlib.contextmanager
def pair(legacy_seat=-1, legacy_relay=False):
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp, contextlib.ExitStack() as stack:
        root = Path(tmp).resolve()
        target = root / "www/slipstream/rooms"
        target.mkdir(parents=True)
        relay = Path("work/legacy_rooms.php") if legacy_relay else Path(__file__).with_name("index.php")
        shutil.copyfile(relay, target / "index.php")
        playtest = os.environ.get("SLIPSTREAM_TEST_LAN") == "1"
        if playtest:
            import socket
            import lan
            with socket.socket() as sock:
                sock.bind((LOOPBACK, 0))
                port = sock.getsockname()[1]
            stack.enter_context(lan.host(lan.address(LOOPBACK), port, root, relay))
        else:
            port, backend = server(root / "www", root / "state")
            stack.callback(stop, backend)
        clients = []
        for n in range(2):
            channel = stack.enter_context(ThreadingHTTPServer((LOOPBACK, 0), Delay))
            channel.port, channel.rng = port, random.Random(920 + n)
            channel.drop = channel.lose = None
            channel.mute = False
            channel.count = Counter()
            thread = threading.Thread(target=channel.serve_forever, daemon=True)
            thread.start()
            stack.callback(channel.shutdown)
            home = root / str(n)
            home.mkdir()
            env = dict(os.environ, HOME=str(home), TMPDIR=str(home), XDG_CONFIG_HOME=str(home),
                       XDG_CACHE_HOME=str(home), XDG_DATA_HOME=str(home), XDG_STATE_HOME=str(home),
                       SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy", no_proxy=LOOPBACK,
                       NO_PROXY=LOOPBACK)
            binary = "work/legacy_client" if n == legacy_seat else "work/room_client"
            if playtest:
                binary = "work/lan_client"
                env["SLIPSTREAM_LAN_ROOM"] = f"{LOOPBACK}:{channel.server_port}"
            app = subprocess.Popen([str(Path(binary).resolve()), str(channel.server_port)],
                                   stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=home, env=env)
            stack.callback(stop, app)
            clients.append(Pilot(app, channel))
            clients[-1].home = home
        try:
            yield clients
        finally:
            for c in clients:
                if c.p.poll() is None:
                    c.p.stdin.write("quit\n")
                    c.p.stdin.flush()
                    c.p.wait(timeout=3)
            print("  Transport", dict(clients[0].link.count + clients[1].link.count))


def until(clients, condition, label, timeout=12, errors=False):
    start = prev = time.monotonic()
    while time.monotonic() - start < timeout:
        time.sleep(.011)
        now = time.monotonic()
        states = [c.send(f"poll {min(now-prev, .05)}") for c in clients]
        prev = now
        if not errors:
            assert not any(s.error for s in states), "Unexpected room leave: " + label
        if condition(*states):
            return
    raise AssertionError("Timed out: " + label + " " + str([(s.phase, s.round, s.stage, s.live,
                                                               s.retry, s.ticks) for s in states]))


def session(clients, race=False):
    a, b = clients
    a.send("race" if race else "host")
    until([a], lambda x: x.code > 0, "host")
    b.send(f"join {a.s.code}")
    until(clients, lambda x, y: x.live and y.live, "both visible")
    assert a.s.seat == 0 and b.s.seat == 1
    if not race:
        b.send("offset")
        until(clients, lambda x, y: x.aim and x.scrap == y.scrap == 5, "eligible throw")


def outage():
    with pair() as clients:
        a, b = clients
        session(clients)
        a.link.mute = True
        until(clients, lambda x, y: x.retry, "outage visible locally")
        start = time.monotonic()
        until(clients, lambda x, y: time.monotonic() - start >= 2.2, "stale peer")
        stale = b.s.live
        assert not a.s.live and not b.s.retry
        a.link.mute = False
        until(clients, lambda x, y: x.live and y.live and x.aim, "both reconnected")
        print("  Partner active during outage:", bool(stale))
        assert not stale, "Disconnected partner continued providing interaction targets"
        a.link.drop = b"throw"
        assert a.send("scrap").sent == 1
        until(clients, lambda x, y: x.ack == y.received == 1, "retried throw")
        a.send("settle")
        b.send("settle")
        assert a.s.scrap == 4 and b.s.scrap == 6 and a.link.drop is None
        a.send("fall")
        until(clients, lambda x, y: y.peerDown, "pilot down")
        b.link.lose = b"V"
        b.send("revive")
        until(clients, lambda x, y: x.revived == 1 and not x.dead and y.paid == 5 and not y.retry, "revive")
        assert b.s.scrap == 1 and a.s.scrap == 4 and b.link.lose is None
        print("PASS reconnect, one scrap throw after request loss, one five-scrap revive after reply loss")


def finish_during_throw(accepted, legacy_seat=-1, legacy_relay=False):
    with pair(legacy_seat, legacy_relay) as clients:
        a, b = clients
        session(clients)
        a.send("grant")
        if accepted:
            a.link.lose = b"throw"
        else:
            a.link.mute = True
        assert a.send("gun").sent == 1 and not a.s.shotgun
        until(clients, lambda x, y: x.retry, "throw interrupted")
        if accepted:
            until(clients, lambda x, y: y.received == 1, "committed throw")
        b.send("finish")
        until(clients, lambda x, y: y.shop, "finish before sender recovered")
        a.link.mute = False
        until(clients, lambda x, y: x.shop and y.shop, "rejoin at shop")
        at_shop = a.s.shotgun, b.s.shotgun
        print("  Shotgun after finish (sender, receiver):", at_shop)
        assert at_shop == ((0, 1) if accepted else (1, 0)), "Throw lost or duplicated"
        a.link.lose = b"A"
        for c in clients:
            c.send("ready")
        until(clients, lambda x, y: x.round == y.round == 2 and x.live and y.live, "next flight")
        assert (a.s.shotgun, b.s.shotgun) == at_shop and a.s.stage == b.s.stage == 2
        assert not b.s.received and not a.s.sent and a.link.lose is None
        print("PASS delayed finish,", "delivered" if accepted else "returned", "gun survives next countdown")


def expiry():
    with pair() as clients:
        a, b = clients
        session(clients)
        a.link.mute = True
        until(clients, lambda x, y: x.error and y.error, "room expiration", timeout=36, errors=True)
        assert a.s.restored and b.s.restored
        a.link.mute = False
        for c in clients:
            c.send("leave")
        session(clients)
        b.link.lose = b"D"
        b.send("fall")
        until(clients, lambda x, y: x.peerDown and not y.retry and b.link.lose is None, "lost death reply")
        a.send("fly")
        until(clients, lambda x, y: x.result and y.result, "co-op skip", timeout=40)
        assert not a.s.shop and not b.s.shop and a.s.winner == b.s.winner == 0
        print("PASS room expiration, save isolation, fresh room, co-op pilot down, skipped shop,",
              a.s.ticks, "real pilot inputs")


def race():
    with pair() as clients:
        a, b = clients
        session(clients, True)
        a.link.lose = b"F"
        a.send("fly")
        until(clients, lambda x, y: x.shop and y.shop, "race finish", timeout=40)
        assert a.link.lose is None and a.s.ticks > 144
        assert all((c.s.score0, c.s.score1, c.s.winner) == (1, 0, 0) for c in clients)
        print("  Real race inputs", a.s.ticks)
        for c in clients:
            c.send("ready")
        until(clients, lambda x, y: x.round == y.round == 2 and x.live and y.live, "rematch")
        assert a.s.score0 == b.s.score0 == 1 and a.s.stage == b.s.stage == 2
        a.send("leave")
        until(clients, lambda x, y: y.error, "explicit departure", errors=True)
        assert a.s.restored and b.s.restored
        print("PASS real-speed race, lost finish reply, exactly one point, next flight, disconnect, save isolation")


if __name__ == "__main__":
    if sys.argv[1:] == ["--expiry"]:
        expiry()
    elif sys.argv[1:] == ["--mixed"]:
        for seat, relay, accepted in [(1, False, False), (0, False, True), (-1, True, True)]:
            print("  Legacy seat", seat, "legacy relay", relay)
            finish_during_throw(accepted, seat, relay)
    else:
        outage()
        finish_during_throw(False)
        finish_during_throw(True)
        race()
