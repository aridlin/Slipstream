"""Isolated two-process Sprint. Optional SDL offscreen screenshots in work/."""
import argparse
from pathlib import Path
import shutil
import time
from types import SimpleNamespace
from check_network import pair, until


def details(c):
    c.p.stdin.write("series\n")
    c.p.stdin.flush()
    keys = "sprint ready peerReady rematch left seed flight crossing first middle last".split()
    values = list(map(int, c.p.stdout.readline().split()))
    assert len(keys) == len(values)
    return SimpleNamespace(**dict(zip(keys, values)))


def play(capture, quick):
    with pair() as clients:
        a, b = clients

        def snap(label):
            if capture:
                for c, aspect in zip(clients, ["portrait", "desktop"]):
                    c.send("snap " + label)
                    shutil.copyfile(c.home / (label + ".png"), Path(f"work/sprint-{aspect}-{label}.png"))

        if capture:
            a.send("portrait")
            b.send("desktop")
            for c in clients:
                c.send("lobby")
            snap("lobby")
        a.send("tap 488" if capture else "sprint")
        until([a], lambda x: x.code > 0, "host sprint")
        b.send(f"join {a.s.code}")
        until(clients, lambda x, y: x.live and y.live, "both visible")
        assert all(details(c).sprint for c in clients)
        first = details(a).seed
        assert first == details(b).seed
        tally, wins = [0, 0], [-1, -1, -1]
        for heat, stage in enumerate([1, 3, 5]):
            assert all(details(c).flight == c.s.stage == stage and not c.s.shop for c in clients)
            lead, chase = clients[heat % 2], clients[1 - heat % 2]
            lead.link.lose = b"F"
            if quick:
                lead.send("finish")
            else:
                lead.send("fly")
                until(clients, lambda x, y: lead.s.ticks >= 350, "head start")
                chase.send("fly")
                if stage == 5:
                    until(clients, lambda x, y: details(lead).crossing, "crossing convoy", timeout=40)
                    snap("crossing")
                elif stage == 1:
                    snap("race")
            result = "E" if stage == 5 else "I"
            until(clients, lambda x, y: x.phase == y.phase == result, "scores", timeout=55)
            assert lead.link.lose is None
            wins[heat] = heat % 2
            tally[heat % 2] += 1
            for c in clients:
                d = details(c)
                assert [d.first, d.middle, d.last] == wins and not c.s.shop, (d, wins, c.s.winner)
                assert [c.s.score0, c.s.score1] == tally and d.rematch == (stage == 5)
            print("PASS flight", stage, "score", tally, "inputs", a.s.ticks, b.s.ticks)
            snap(f"heat-{stage}")
            before = a.s.round
            if stage == 5:
                a.link.lose = b"A"
            a.send("tap 520" if capture else "ready")
            until(clients, lambda x, y: details(a).ready and details(b).peerReady, "one vote")
            assert a.s.phase == b.s.phase == result and a.s.round == b.s.round == before
            if stage == 5:
                snap("offer")
                assert a.link.lose is None
                # One vote must remain an offer, even past the countdown interval.
                start = time.monotonic()
                until(clients, lambda x, y: time.monotonic() - start > 1.65, "wait for consent")
                assert a.s.phase == b.s.phase == "E"
            start = time.monotonic()
            b.send("ready")
            until(clients, lambda x, y: x.round == y.round == before + 1 and x.live and y.live, "two votes")
            print("  Next heat live in %.2f s" % (time.monotonic() - start))
        for c in clients:
            d = details(c)
            assert c.s.score0 == c.s.score1 == 0 and d.seed == first and d.flight == 1
            assert d.first == d.middle == d.last == -1 and not d.ready and not d.peerReady
        snap("rematch")
        print("PASS same route, clean scores, two opt-in votes, no re-invite")
        # A double fall retries the current heat and never scores.
        for c in clients:
            c.send("fall")
        until(clients, lambda x, y: x.result and y.result, "double fall")
        assert all(c.s.winner == -1 and c.s.score0 == c.s.score1 == 0 for c in clients)
        for c in clients:
            c.send("ready")
        until(clients, lambda x, y: x.live and y.live, "replay heat")
        for stage in [1, 3, 5]:
            assert details(a).flight == details(b).flight == stage
            b.send("finish")
            if stage != 5:
                until(clients, lambda x, y: x.result and y.result, "result")
                a.send("ready")
                b.send("ready")
                until(clients, lambda x, y: x.live and y.live, "continue")
        until(clients, lambda x, y: x.phase == y.phase == "E", "final score")
        b.send("leave")
        until(clients, lambda x, y: details(a).left, "rival departure")
        assert not details(a).rematch and a.s.score1 == 3 and b.s.restored
        snap("left")
        assert a.send("leave").restored
        print("PASS retry, second series, 0-3 result retained after departure, solo state restored")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--capture", action="store_true")
    parser.add_argument("--quick", action="store_true", help="use terminal deck fixtures in both series")
    args = parser.parse_args()
    play(args.capture, args.quick)
