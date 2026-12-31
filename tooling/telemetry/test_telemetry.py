#!/usr/bin/env python3
"""Exercise the actual PHP intake in CLI processes with synthetic input only."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

import report

PHP = Path(__file__).with_name("index.php").resolve()
NOW = 21_000 * 86400
FAKE = dict(schema=1, game="0.4.0", platform="linux", run="ab" * 16, seq=0, difficulty=1,
            stage=2, outcome="stage", active_ms=12000)
CALL = r"""
require $argv[1];
$r = json_decode(stream_get_contents(STDIN), true, 6, JSON_THROW_ON_ERROR);
echo \Slipstream\intake($r['headers'], $r['body'], $r['dir'], $r['now']);
"""


class Telemetry(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.db = self.root / "private"
        self.db.mkdir(mode=0o700)
        self.www = self.root / "www"
        self.www.mkdir(mode=0o700)

    def send(self, batch=FAKE, *, now=NOW, **headers):
        body = batch if isinstance(batch, str) else json.dumps(batch)
        request = dict(REQUEST_METHOD="POST", REQUEST_URI="/slipstream/telemetry/",
                       CONTENT_TYPE="application/json", CONTENT_LENGTH=str(len(body)),
                       DOCUMENT_ROOT=str(self.www), REMOTE_ADDR="192.0.2.1",
                       HTTP_USER_AGENT="SYNTHETIC-CLIENT", HTTP_COOKIE="SYNTHETIC-COOKIE")
        request.update(headers)
        payload = dict(body=body, now=now, dir=str(self.db), headers=request)
        result = subprocess.run(["php", "-r", CALL, str(PHP)], input=json.dumps(payload),
                                check=True, capture_output=True, text=True)
        self.assertEqual(result.stderr, "")
        return int(result.stdout)

    def rows(self):
        return list(report.read_records(self.db, 30, NOW // 86400))

    def test_strict_envelope(self):
        for status, headers in [(405, dict(REQUEST_METHOD="GET")),
                                (404, dict(REQUEST_URI="/slipstream/telemetry/?other=1")),
                                (415, dict(CONTENT_TYPE="text/plain")),
                                (415, dict(HTTP_CONTENT_ENCODING="gzip")),
                                (400, dict(CONTENT_LENGTH="1")),
                                (503, dict(DOCUMENT_ROOT=str(self.root)))]:
            self.assertEqual(self.send(**headers), status)
        self.assertEqual(self.send("x" * 32769), 413)
        self.assertEqual(self.send(""), 413)
        self.assertEqual(self.send("{"), 400)
        self.assertEqual(self.send('{"schema":1,' + json.dumps(FAKE)[1:]), 400)
        self.assertEqual(self.rows(), [])

    def test_no_unrecognized_data(self):
        for override in [dict(run="bad"), dict(player="a"*31), dict(player=None), dict(schema=2),
                         dict(game="custom text"), dict(username="placeholder"), dict(seq=-2),
                         dict(stage=31), dict(contracts=8), dict(shots=True), dict(rockets=3.0),
                         dict(resumed=2), dict(outcome="unknown"), dict(synthetic=1)]:
            self.assertEqual(self.send(FAKE | override), 400)
        self.assertEqual(self.send({k: v for k, v in FAKE.items() if k != "run"}), 400)
        self.assertEqual(self.send(), 204)
        self.assertEqual(self.rows(), [FAKE])
        for path in self.db.iterdir():
            data = path.read_text()
            for omitted in ["192.0.2.1", "SYNTHETIC-CLIENT", "SYNTHETIC-COOKIE"]:
                self.assertNotIn(omitted, data)

    def test_parallel_retries_and_conflicts(self):
        with ThreadPoolExecutor(4) as pool:
            result = list(pool.map(self.send, [FAKE] * 8))
        self.assertEqual(result, [204] * 8)
        self.assertEqual(self.send(dict(reversed(list(FAKE.items())))), 204)
        self.assertEqual(self.send(FAKE | dict(kills=9)), 409)
        self.assertEqual(self.rows(), [FAKE])

    def test_daily_retention_and_prune(self):
        self.assertEqual(self.send(now=NOW-30*86400), 204)
        self.assertEqual(self.send(FAKE | dict(seq=1), now=NOW-29*86400), 204)
        self.assertEqual(self.send(FAKE | dict(seq=2)), 204)
        batches = [r for f in self.db.glob("leg-*.json") for r in json.loads(f.read_text())]
        self.assertEqual(sorted(r["batch"]["seq"] for r in batches), [1, 2])
        for path in self.db.glob("leg-*.json"):
            rows = json.loads(path.read_text())
            for row in rows:
                row["day"] = 0
            path.write_text(json.dumps(rows))
        subprocess.run(["php", str(PHP), "--prune"], check=True,
                       env={**os.environ, "SLIPSTREAM_TELEMETRY_DIR": str(self.db)})
        self.assertEqual(self.rows(), [])

    def test_limits_and_storage_failure(self):
        metadata = self.db / "limits.json"
        metadata.write_text(json.dumps(dict(day=NOW//86400, minute=NOW//60, count=600)))
        self.assertEqual(self.send(), 429)
        self.assertEqual(self.send(now=NOW+60), 204)
        shard = next(self.db.glob("leg-*.json"))
        shard.write_text("invalid")
        self.assertEqual(self.send(now=NOW+60), 503)
        self.assertEqual(shard.read_text(), "invalid")

    def test_guarded_report_ignores_smoke(self):
        rows = [dict(day=NOW//86400, batch=FAKE | dict(game="0.4.0-telemetry-smoke")),
                dict(day=NOW//86400, batch=FAKE)]
        shard = self.db / "leg-01.php"
        shard.write_text("<?php http_response_code(404); exit; ?>\n" + json.dumps(rows))
        groups = report.report(self.db, today=NOW//86400)
        self.assertEqual(len(groups), 1)
        self.assertEqual(groups[0]["game"], FAKE["game"])

    def test_aggregate_report(self):
        rich = FAKE | dict(player="cd"*16, resumed=1, kills=2, drones=1, rides=1, grabs=4,
                           climbs=1, dashes=2, rockets=1, rewinds=1, falls=1, perfects=2,
                           contracts=5, gun=2, upgrades=2, scrap=1, reached=10, shots=5,
                           deaths=1, purchases=2, shop_ms=4000)
        self.assertEqual(self.send(rich), 204)
        self.assertEqual(self.send(FAKE | dict(run="11"*16, outcome="defeat", active_ms=6000)), 204)
        self.assertEqual(self.send(FAKE | dict(stage=3, seq=1)), 204)
        a, b = report.report(self.db, today=NOW//86400)
        self.assertEqual(a["distinct_player_tokens"], 1)
        self.assertEqual(a["delivered_pct"], 50)
        self.assertEqual(a["metrics"]["active_ms"]["median"], 9000)
        self.assertEqual(a["metrics"]["kills"]["reported"], 1)
        self.assertEqual(a["contracts"]["side"], 1)
        self.assertEqual(b["stage"], 3)
        for token in [rich["player"], rich["run"]]:
            self.assertNotIn(token, json.dumps([a, b]))


if __name__ == "__main__":
    unittest.main()
