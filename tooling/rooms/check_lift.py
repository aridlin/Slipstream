"""Private duo test with offscreen views and a live loopback relay."""
import shutil
import time
from pathlib import Path
from types import SimpleNamespace
from check_network import pair, session, until
from check_reconnect import depart


def status(c):
    c.p.stdin.write("lift state\n")
    c.p.stdin.flush()
    keys = "dual role peer can_join rail firing kills ally shared rotary belt fuel scrap release vy live style dead launched shots peer_suit suit"
    data = list(map(float, c.p.stdout.readline().split()))
    assert len(data) == len(keys.split())
    return SimpleNamespace(**dict(zip(keys.split(), data)))


def snap(c, name):
    c.send("snap " + name)
    shutil.copyfile(c.home / (name + ".png"), Path("work") / (name + ".png"))


def drill():
    with pair() as clients:
        a, b = clients
        a.send("desktop")
        b.send("portrait")
        a.send("suit 2")
        b.send("suit 1")
        session(clients)
        until(clients, lambda x, y: status(a).peer_suit == 1 and status(b).peer_suit == 2, "peer suits")
        assert status(a).suit == 2 and status(b).suit == 1
        print("PASS independent suit choices over the private relay")
        for stage in range(1, 4):
            a.send("finish")
            until(clients, lambda x, y: x.phase == y.phase == "I", "travel")
            depart(clients, stage + 1)
        assert status(a).dual and status(b).dual
        a.send("lift start")
        snap(a, "capture")
        a.link.lose = b'P'
        a.send("lift board 36")
        assert status(a).role == 1
        until(clients, lambda x, y: status(b).can_join, "friendly gunship")
        assert status(b).shared == 16
        snap(a, "cockpit")
        snap(b, "winch-offer")
        before = status(b)
        b.send("lift board 9")
        assert status(b).role == 2
        snap(b, "winching")
        b.send("lift idle 65")
        assert status(b).rail
        b.link.lose = b'P'
        until(clients, lambda x, y: status(a).peer == 2, "gunner latched")
        until(clients, lambda x, y: x.live and y.live, "paired before turn")
        assert a.link.count["lost_reply"] == b.link.count["lost_reply"] == 1
        b.link.lose = b'P'
        interrupted = False
        for _ in range(85):
            for c in clients:
                c.send("poll .014")
            a.send("lift fly 2")
            b.send("lift idle 2")
            interrupted |= bool(b.s.retry)
            time.sleep(.014)
        assert interrupted and b.link.count['lost_reply'] == 2 and b.s.live
        assert status(a).role == 1 and status(b).rail
        for _ in range(99):
            for c in clients:
                c.send("poll .014")
            a.send("lift fly 2")
            b.send("lift idle 2")
            time.sleep(.014)
        assert status(a).launched == status(b).launched == 1
        snap(a, "drone-pass")
        b.send("lift shoot 10")
        snap(b, "door-gun")
        snap(a, "pilot-in-flight")
        b.send("lift shoot 28")
        until(clients, lambda x, y: status(a).ally == 2, "door gun takedown")
        after = status(b)
        assert status(a).shots > 0
        assert after.firing and after.kills == before.kills + 1
        assert (after.scrap, after.belt, after.rotary) == (before.scrap, before.belt, before.rotary)
        print("PASS cockpit, winch, rail, moving formation, mounted kill, shared damage and preserved wallet")
        a.link.mute = True
        until(clients, lambda x, y: not y.live, "lost pilot")
        b.send("lift idle 1")
        s = status(b)
        assert not s.role and not s.dead and not s.firing and s.vy > 0 and s.release > 0
        a.link.mute = False
        a.send("lift idle 1")
        until(clients, lambda x, y: x.live and y.live, "rejoin")
        assert not status(b).role
        a.send("leave")
        print("PASS automatic safety release on outage and no involuntary re-attach")


if __name__ == "__main__":
    drill()
