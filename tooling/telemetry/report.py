#!/usr/bin/env python3
"""Read private Slipstream observation shards and print aggregate results."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import statistics
import time

COUNTS = ("active_ms shop_ms shots kills deaths falls rewinds purchases rockets drones rides "
          "grabs climbs dashes perfects scrap reached").split()


def read_records(directory, days, today):
    for path in sorted(directory.glob("leg-[0-9a-f][0-9a-f].*")):
        if path.suffix not in (".php", ".json"):
            continue
        payload = path.read_text(encoding="ascii")
        if path.suffix == ".php":
            payload = payload.removeprefix("<?php http_response_code(404); exit; ?>\n")
        for record in json.loads(payload):
            if record["batch"]["game"].endswith("-telemetry-smoke"):
                continue
            if today - days < record["day"] <= today:
                yield record["batch"]


def summarize(rows):
    runs = set()
    players = set()
    outcomes = Counter()
    guns = Counter()
    counters = defaultdict(list)
    contracts = []
    for row in rows:
        runs.add(row["run"])
        if "player" in row:
            players.add(row["player"])
        outcomes[row["outcome"]] += 1
        if "gun" in row:
            guns[row["gun"]] += 1
        if "contracts" in row:
            contracts.append(row["contracts"])
        for name in COUNTS:
            if name in row:
                counters[name].append(row[name])
    completed = outcomes["stage"] + outcomes["victory"]
    samples = len(rows)
    return {
        "observations": samples,
        "distinct_runs": len(runs),
        "distinct_player_tokens": len(players),
        "observations_with_player_token": sum("player" in r for r in rows),
        "resumed": sum(r.get("resumed", 0) for r in rows),
        "outcomes": dict(outcomes),
        "delivered_pct": round(completed * 100 / samples, 2),
        "gun_observations": dict(guns),
        "contracts": {
            "reported": len(contracts),
            **{name: sum(bool(v & bit) for v in contracts)
               for bit, name in [(1, "express"), (2, "mission"), (4, "side")]},
        },
        "metrics": {name: {"reported": len(values), "sum": sum(values),
                           "mean": round(statistics.mean(values), 2),
                           "median": statistics.median(values)}
                    for name, values in counters.items()},
    }


def report(directory, days=30, today=None):
    if today is None:
        today = int(time.time()) // 86400
    groups = defaultdict(list)
    for batch in read_records(directory, days, today):
        key = (batch["game"], batch["platform"], batch["difficulty"], batch["stage"])
        groups[key].append(batch)
    return [dict(game=v, platform=p, difficulty=d, stage=s, **summarize(rows))
            for (v, p, d, s), rows in sorted(groups.items())]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--days", type=int, default=30)
    parser.add_argument("--json", action="store_true", help="include all available counters")
    args = parser.parse_args()
    if not args.directory.is_dir() or not 1 <= args.days <= 30:
        parser.error("Choose an existing private directory and 1 to 30 days.")
    rows = report(args.directory, args.days)
    if args.json:
        print(json.dumps(rows, indent=2, sort_keys=True))
    elif not rows:
        print("No observations in this period.")
    else:
        print("BUILD        PLATFORM  DIFF LEG   RUNS OBSERVED DELIVERED LOST RETRY  MEDIAN PLAY")
        for r in rows:
            outcome = r["outcomes"]
            median = r["metrics"]["active_ms"]["median"] / 1000
            print(f"{r['game']:<12} {r['platform']:<9} {r['difficulty']:>4} {r['stage']:>3}"
                  f" {r['distinct_runs']:>6} {r['observations']:>8} {r['delivered_pct']:>8.1f}%"
                  f" {outcome.get('defeat', 0):>4} {outcome.get('retry', 0):>5} {median:>10.1f}s")


if __name__ == "__main__":
    main()
