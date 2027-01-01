# Slipstream rooms

Deploy only `index.php` at `/slipstream/rooms/` with PHP 8.1+ on a 64-bit host. Serve POST and OPTIONS without redirects or caching. Use a single local filesystem shared by all workers, with advisory locks and atomic rename. Serve the release client over HTTPS. Cross-origin web builds send plain text without cookies.

## Storage

The default state directory is `.slipstream-rooms-v1` beside the document root. To override it set `SLIPSTREAM_ROOM_DIR` to an absolute, private path outside every web root. The directory needs mode 0700, writable by PHP. Its parent must exist. Never include these temporary files in a game distribution or a public backup.

On a jailed server reporting `DOCUMENT_ROOT=/`, provision `/.slipstream-rooms-v1` with mode 0700 and a `.htaccess` containing exactly `Require all denied` followed by a newline. Verify that HTTP access to it is denied. The endpoint checks this configuration before using the vault. Data files also begin with an exit guard.

The room service keeps the latest state for each seat. It issues separate random seat tokens and stores only their digests. Never log request bodies or responses. A room closes after 25 seconds without a pilot's heartbeat. Expired entries are reclaimed on shard access. There are 64 room shards of up to 32 rooms each. Creation and joining share a limit of 60 requests per minute per address.

## Protocol S1

Fields are space-separated ASCII. Both seats use the same seed. Session sequence numbers start at 1 and keep increasing across rounds. Retransmit an unresolved poll with its original number.

```text
S1 C mode
S1 J code
  S1 code token seat mode seed

S1 P code token seq round action scrap revived pose
  S1 seq round stage phase ms winner down ready s0 s1 revive0 revive1 cost0 cost1 peerScrap peerPose [peerAgeMs acceptedPoseSeq]

S1 L code token
  S1 OK
```

- Mode `R` is Race and `C` is Co-op. Seat 0 creates a room, seat 1 joins its six-digit code.
- Phase `W` waits for a guest. `B` counts down for 3000 ms. `G` is flight, `I` is intermission, `E` is the final result and `X` indicates a disconnected peer.
- Action `P` reports state, `D` reports death, `V` revives a downed partner in Co-op with five or more scrap, `F` reports a finish and `A` readies a pilot for departure. A pose is one 1–380 character word from `A-Za-z0-9_,.:-`, or `-` while unavailable.
- The server orders events, freezes the first finish and credits one point in Race. Both pilots have to ready up for the next countdown. A wipe advances the round and repeats the same stage. The down and ready masks use bits 1 and 2 for seats 0 and 1. The winner is a seat number or −1 on a wipe or unfinished flight.
- Revival counters are per recipient. Send the count your client has applied to prevent a delayed death or stale pose from undoing a revive. Costs are cumulative per payer. Deduct each increase exactly once. Counters and costs reset each round.
- The optional last two numbers let clients detect an absent peer and settle a throw at the finish. Peer age is milliseconds since their most recent poll. At 1,500 ms, the client suppresses interaction until a fresh heartbeat. The final number is the sender's last poll sequence **accepted into the current flight**, reset each round. The relay can acknowledge a repeated poll after a finish without accepting the throw. A missing sequence or −1 gives no proof of rejection and never triggers a refund for a transmitted throw. Earlier clients ignore the suffix.
- Clients simulate movement, collisions, scrap acquisition and completion. The relay arbitrates the reports and does not independently replay a pilot's flight.

### Sprint

Use `S1 C S` for a three-heat race. A capable joining pilot appends ` S` to the ordinary join request for any mode. Earlier relays reject this additional field with HTTP 400 before reserving a seat. Clients retry a rejected join once using the original form for classic rooms. A classic client joining a Sprint gets HTTP 426 and leaves the seat free. Existing Race and Co-op invites and stage counts remain unchanged.

Sprint flies stages 1, 3 and 5, with a fresh identical loadout each heat and one point awarded for each finish. Both pilots down repeats the same stage. Pilots vote A after each result instead of entering a shop. An opening countdown lasts three seconds. Later countdowns last 1.5 seconds.

Both pilots can vote A in phase E to race the same Sprint again. The relay resets points and returns to stage 1 only when both votes arrive in that round. Round numbers and poll sequences continue across rematches, so an old finish or vote cannot be applied twice. Leaving the final screen closes the offer and preserves the scoreboard in phase X for the remaining pilot.

Run `make test-sprint` for two native clients against the private local worker. After building `work/room_client`, use `python3 -B tooling/rooms/check_sprint.py --capture` for desktop and portrait captures in work/. Add `--quick` to exercise voting and menus with last-deck fixtures.

### Flight suits

A compatible relay adds `SUIT1 n` to the end of the pose reply. The number is the peer's current cosmetic selection, from 0 to 3. Once the client sees this extension it may send a trailing suit number on in-flight pose requests. Legacy clients omit the number and default to 0. A peer can never unlock a local suit or change the player's profile.

The relay records the number only with an accepted pose. Retries and out-of-order packets cannot roll it back. A missing extension leaves older servers on the original request format. Run `make test-rooms` to exercise the protocol and `make test-room-lan` to check two different designs across two native clients.

### Co-op poses

A resting slide value of −1 advertises support for crew actions. Older clients clamp this to zero. Once a peer advertises support, the damage word can end in `:sent:action:item:ack:pilot:x:y:z`. The counters acknowledge each hand catch, harpoon pull or throw once per round. Pilot is the occupied jet index or −1. XYZ gives the displacement in millimetres. Race uses the existing pose for drafting.

On flights 5 and 10 a resting slide of −2 advertises moving supports as well as crew actions. Only after receiving that advertisement may a client append `:ticks:part:x:z` to the eight crew fields. Ticks is the local encounter age at 144 Hz capped at 2160. Part is the unique lifetime of the courier or cargo pallet in milliseconds, or zero when off the moving deck. X and Z locate the boots in millimetres on its top. Receivers join a previously unseen event at that age. Once a local pilot has armed the event, subsequent updates cannot move a deck under their feet. Downed spectators keep following it during their pause. The relay treats the pose as opaque.

On flight 25 a resting slide of −3 advertises all five air battle clocks. The suffix becomes `:pass0:pass1:pass2:pass3:pass4:part:x:z`. Each clock runs from 0 to 836 ticks at the same rate. The second pass sheds a wing with part 3480 and a lateral half-width of 5800 mm. The intact sling at that station keeps its own motion. A peer that advertises only the original crew actions receives no suffix.

## Distance records

```text
D1 day board metres milliseconds
  D1 best
```

All inputs are unsigned decimal integers. Use day 0 for Endless, or the UTC day since 1970 for Daily. The server accepts today and yesterday to let flights finish across midnight. Sport, Rush and Redline occupy boards 0–2 on Standard, 3–5 on Assist and 6–8 on Expert.

Send zero metres and milliseconds to read a record. A positive report can raise the maximum. The guarded distance file keeps one high value per board, without names or ghost data. Values are client-reported with basic range and speed checks. The relay does not replay inputs.

## Local verification

Run `python3 -B tooling/rooms/test_rooms.py` from the repository root with `TMPDIR` set to a writable test directory. It starts two PHP workers on loopback with temporary, synthetic room state. The suite advances the local fixture clock for repeated rounds, and checks a real three-second countdown separately.

Run `python3 -B tooling/rooms/check_sections.py` for two headless loopback clients, delayed updates, moving landings, spectator mode and five-scrap revives on flights 5, 10 and 25. Only these three encounters are exercised. The private fixture advances through the other rounds using finish and ready messages.
