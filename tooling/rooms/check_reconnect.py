"""Two real Linux room clients with delayed loopback traffic and selected packet loss.

Build work/room_client first, then run python3 -B tooling/rooms/check_reconnect.py
from the repository root. The crew input driver uses deck, fall and finish fixtures
to reproduce exact packet races. Shop orders use keyboard controls and earned cash.
"""
import argparse
from types import SimpleNamespace
from check_network import pair, session, until


def crew(c):
    c.p.stdin.write("crew state\n")
    c.p.stdin.flush()
    keys = ("pilot remote millimetres floor reserved pending cash order pickup arc "
            "collected supplies seed shield").split()
    values = list(map(int, c.p.stdout.readline().split()))
    assert len(keys) == len(values), "Crew input driver terminated"
    return SimpleNamespace(**dict(zip(keys, values)))


def depart(clients, stage):
    a, b = clients
    number = a.s.round + 1
    assert a.s.phase == b.s.phase == "I"
    for c in clients:
        c.send("crew cargo" if crew(c).supplies else "ready")
    until(clients, lambda x, y: x.round == y.round == number and x.live and y.live, "next flight")
    assert a.s.stage == b.s.stage == stage and crew(a).seed == crew(b).seed
    for c in clients:
        assert not any((c.s.dead, c.s.peerDown, c.s.paid, c.s.revived, crew(c).reserved))


def orders():
    with pair() as clients:
        a, b = clients
        session(clients)
        for stage in range(1, 7):
            if stage == 4:
                # The sender has a shotgun available. The recipient already
                # reserved their spare slot at the previous Floormart.
                a.send("grant")
                b.send("offset")
                until(clients, lambda x, y: x.aim, "line up the throw")
                thrown = a.send("gun").sent
                if thrown:
                    until(clients, lambda x, y: x.ack == y.received == 1, "unexpected throw")
                    b.send("settle")
                print("  Flight 4, accepted throws to a reserved slot:", thrown)
            b.send("finish")
            until(clients, lambda x, y: x.phase == y.phase == "I", "flight complete")
            if stage % 2:
                assert a.s.shop and b.s.shop
            else:
                assert crew(a).supplies and crew(b).supplies
            if stage == 3:
                b.send("crew order")
                assert crew(b).order and crew(b).pickup == 7
            depart(clients, stage + 1)
            if stage >= 3:
                assert crew(b).order and not crew(b).arc
        # The downed player should still collect their paid order when the
        # other pilot finishes. Drop the death and finish acknowledgements.
        b.link.lose = b"D"
        b.send("fall")
        until(clients, lambda x, y: x.peerDown and b.link.lose is None, "death committed")
        a.link.lose = b"F"
        a.send("finish")
        until(clients, lambda x, y: x.result and y.result, "skipped Floormart")
        assert a.link.lose is None and not a.s.shop and not b.s.shop
        order = crew(b)
        print("  Flight 7, shotgun in recipient inventory:", b.s.shotgun,
              "prepaid Arc Caster held:", order.arc, "still pending:", order.order)
        assert not thrown and a.s.shotgun and not b.s.shotgun, "Paid weapon slot was overwritten"
        assert not order.pickup and not order.order and order.arc and order.collected
        assert not crew(a).collected
        depart(clients, 8)
        assert crew(b).arc and not crew(b).order and a.s.shotgun
        print("PASS paid reservation, skipped Floormart pickup and next-flight inventory")


def steering():
    with pair() as clients:
        a, b = clients
        session(clients)
        a.send("crew steer")
        until(clients, lambda x, y: crew(b).remote == 0, "partner sees cockpit")
        b.send("settle")
        target = crew(a).millimetres
        assert target == 5000 and abs(crew(b).millimetres - target) <= 1

        # No packet reaches the server from the pilot while the passenger
        # continues polling. Both simulations should let the aircraft trim.
        a.link.mute = True
        until(clients, lambda x, y: x.retry and not x.live and not y.live, "stale steering")
        assert not b.s.retry
        for c in clients:
            assert not c.send("scrap").sent
            assert c.s.scrap == 5
            c.send("settle")
            assert 0 < crew(c).millimetres < target and crew(c).pilot == -1
            c.send("settle")
            c.send("settle")
            assert abs(crew(c).millimetres) <= 1 and crew(c).floor == 0
        a.link.mute = False
        until(clients, lambda x, y: x.live and y.live and crew(b).remote == -1, "disengaged cockpit")
        b.send("crew steer")
        until(clients, lambda x, y: crew(a).remote == 0, "guest takes controls")
        a.send("settle")
        assert abs(crew(a).millimetres - target) <= 1
        print("PASS 5 m displacement, stale pilot and targeting suppressed, neutral trim and guest takeover")


def wipe():
    with pair() as clients:
        a, b = clients
        session(clients)
        seed = crew(a).seed

        # B's death reaches the relay, but its response is lost. Keep B
        # offline until A has paid and retried the same V twice.
        b.link.lose = b"D"
        b.send("fall")
        until(clients, lambda x, y: y.retry and b.link.lose is None, "death reply lost")
        b.link.mute = True
        until(clients, lambda x, y: x.peerDown, "death observed")
        a.link.drop = a.link.lose = b"V"
        assert a.send("revive").scrap == 0
        assert crew(a).reserved == 5 and crew(a).pending
        until(clients, lambda x, y: x.retry and a.link.drop is None, "revive request lost")
        assert a.send("revive").scrap == 0 and crew(a).reserved == 5
        until(clients, lambda x, y: x.paid == 5 and not x.retry, "revive confirmed")
        assert a.link.lose is None and not a.s.peerDown and a.s.scrap == 0
        assert not crew(a).reserved and not crew(a).pending
        assert b.s.dead and b.s.retry and not b.s.revived
        b.link.mute = False
        until(clients, lambda x, y: x.live and y.live and y.revived == 1, "late death invalidated")
        assert not b.s.dead and crew(b).floor >= 0 and crew(b).shield and b.s.scrap == 5
        assert a.s.paid == 5 and a.s.scrap == 0

        # B reserves a rescue then dies before the next network poll.
        # Neither the unpaid rescue nor A's earlier spend survives a wipe.
        a.link.drop = b"D"
        a.send("fall")
        until(clients, lambda x, y: y.peerDown, "other pilot down")
        assert a.link.drop is None
        b.send("revive")
        assert crew(b).reserved == 5
        b.link.lose = b"D"
        b.send("fall")
        until(clients, lambda x, y: x.result and y.result, "simultaneous wipe")
        assert b.link.lose is None and a.s.winner == b.s.winner == -1
        assert not crew(b).reserved and not b.s.paid and b.s.scrap == 5
        assert a.s.scrap == 0 and not a.s.shop and not b.s.shop
        a.link.drop = b.link.lose = b"A"
        depart(clients, 1)
        assert a.link.drop is None and b.link.lose is None and crew(a).seed == seed
        assert a.s.scrap == b.s.scrap == 5
        print("PASS stale death after revival, one five-scrap charge, double fall, refund and same-seed retry")

        # Keep the fixed-step simulation moving during an actual flight.
        # Neither the relay nor an injected finish can advance this pilot.
        a.send("fly")
        until(clients, lambda x, y: x.ticks >= 240, "takeoff")
        departure = a.s.ticks
        a.link.mute = True
        until(clients, lambda x, y: x.retry and not y.live, "midair outage")
        airborne = a.s.ticks
        assert airborne > departure and a.s.phase == "G"
        a.link.mute = False
        until(clients, lambda x, y: x.live and y.live, "midair reunion")
        assert a.s.ticks > airborne and crew(a).seed == seed
        until(clients, lambda x, y: x.shop and y.shop, "flight after reconnect", timeout=40)
        assert a.s.winner == b.s.winner == 0 and a.s.ticks > 1440
        print("PASS live flight through outage, pilot inputs:", a.s.ticks)


def checkpoints():
    with pair() as clients:
        a, b = clients
        session(clients)
        a.send("fall")
        until(clients, lambda x, y: y.peerDown, "pilot down")
        b.link.lose = b"V"
        b.send("revive")
        until(clients, lambda x, y: y.retry and b.link.lose is None, "committed revive reply lost")
        b.link.mute = True
        until(clients, lambda x, y: x.revived == 1, "partner revived")
        assert not a.s.dead and crew(a).floor >= 0
        a.send("finish")
        until(clients, lambda x, y: x.shop, "survivors reach shop")
        assert b.s.retry and crew(b).reserved == 5
        b.link.mute = False
        until(clients, lambda x, y: x.shop and y.shop, "resumer reaches shop")
        assert b.s.paid == 5 and b.s.scrap == 0 and not crew(b).reserved and not crew(b).pending
        depart(clients, 2)

        # No purchase on insufficient funds, and a downed partner costs
        # this checkpoint's supply stop. Both advance.
        a.send("fall")
        until(clients, lambda x, y: y.peerDown, "down before supplies")
        assert b.send("revive").scrap == 0 and not crew(b).reserved
        b.send("finish")
        until(clients, lambda x, y: x.result and y.result, "supplies skipped")
        assert not crew(a).supplies and not crew(b).supplies and not b.s.paid
        depart(clients, 3)

        # A finishes before its queued V can be sent. A still gets the
        # five scrap back, but neither pilot is eligible for a shop.
        b.send("fall")
        until(clients, lambda x, y: x.peerDown, "down before market")
        assert a.send("revive").scrap == 0 and crew(a).reserved == 5
        a.link.lose = b"F"
        a.send("finish")
        until(clients, lambda x, y: x.result and y.result, "Floormart skipped")
        assert a.link.lose is None and not a.s.shop and not b.s.shop
        assert not crew(a).reserved and a.s.scrap == 5 and not a.s.paid and not b.s.revived
        depart(clients, 4)
        assert a.s.scrap == 5 and b.s.scrap == 0
        a.send("leave")
        until(clients, lambda x, y: y.error, "solo restored", errors=True)
        assert a.s.restored and b.s.restored
        print("PASS committed cost at shop, insufficient funds, supply skip, unsent cost at finish and solo restore")


if __name__ == "__main__":
    cases = {f.__name__: f for f in (steering, wipe, checkpoints, orders)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=cases)
    selected = parser.parse_args().case
    for name in ([selected] if selected else cases):
        cases[name]()
