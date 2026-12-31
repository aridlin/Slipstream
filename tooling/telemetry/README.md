# Slipstream balance observations

New desktop profiles send a short summary of each flight segment and link runs using a random profile ID by default. Settings → Data lets players opt out or disable linking separately. Existing choices are preserved. Web and Android stay offline. Each accepted observation covers one stage of one run, including attempts spent on rewinds. Retrying the route starts a new run. Delivery, defeat, retry and departure are separate outcomes. The report describes the shared observations, so a player who opts out is absent from the sample.

## Install the intake

Use PHP 8.1 or later with JSON and a local filesystem that supports exclusive locks and atomic renames. The collector has no database dependency, telemetry account, shared secret or read endpoint.

1. Copy only `index.php` to the site's `/slipstream/telemetry/` directory. Serve that directory's index through PHP over HTTPS. Keep the report, test script and data outside all document roots.
2. Create an empty, dedicated directory with mode `0700` owned by the PHP worker. Set `SLIPSTREAM_TELEMETRY_DIR` to its absolute path for both the worker and any scheduled maintenance. The collector returns HTTP 503 when the path is missing, writable by other users, or inside the document root.
3. Route the exact trailing-slash URL to the script without redirects. Limit POST bodies to 32 KiB. Exclude this route from access logging, body capture and request tracing at the host, proxy and CDN. The PHP script does not retain network addresses, user agents, cookies or headers. Hosting services can still see connection metadata.
4. Schedule a daily prune even if the site is idle. Set the same private directory in the scheduler. Apply the same retention window to exports and backups, or leave these shards out of backups.

Example Apache settings for a dedicated site directory follow. Use the actual path and service account on the host.

```apache
<Directory "/var/www/site/slipstream/telemetry">
    Options -Indexes
    DirectoryIndex index.php
    LimitRequestBody 32768
    SetEnv SLIPSTREAM_TELEMETRY_DIR /var/lib/slipstream-telemetry
</Directory>
SetEnvIf Request_URI "^/slipstream/telemetry/" omit_slipstream_telemetry
```

Add `env=!omit_slipstream_telemetry` to the virtual host's access log directive or combine it with the existing exclusions. Ensure the private directory is inaccessible through aliases, symlinks and other virtual hosts. Confirm the environment variable reaches PHP when using a separate PHP worker pool.

```sh
SLIPSTREAM_TELEMETRY_DIR=/var/lib/slipstream-telemetry php /var/www/site/slipstream/telemetry/index.php --prune
```

For a jailed host where PHP sees the document root as `/`, the collector also supports a dedicated `/.slipstream-telemetry` directory with mode 0700 and an exact `Require all denied` line ending in a newline in its .htaccess. Each record file in this configuration uses a PHP guard and a .php suffix. Verify that HTTP access to the folder and records is denied. Run the report only over a trusted private copy. The first accepted submission each UTC day triggers pruning. On an idle site, use an independent scheduled job to enforce the retention period.

## Wire format

Send one flat JSON object per POST to `/slipstream/telemetry/`. Use `Content-Type: application/json` and a fixed content length. All numbers are JSON integers. Plain ASCII keys and values only. Duplicate or unrecognized fields, string escapes, nested objects and encoded bodies are rejected.

| Required key | Accepted values |
| --- | --- |
| `schema` | `1` |
| `game` | Build version such as `0.4.0`, up to 32 characters |
| `platform` | `linux` or `windows` |
| `run` | Random 128-bit run identifier as 32 lowercase hex digits |
| `seq` | Zero-based sequence, at most 10,000,000 |
| `difficulty`, `stage` | 0–2 and 1–30 respectively |
| `outcome` | `stage`, `victory`, `defeat`, `leave`, `retry` or `suspend` |
| `active_ms` | Active time in milliseconds, 0–4,294,967,295 |

Optional keys describe activity within the segment.

| Key | Accepted values |
| --- | --- |
| `player` | Optional random, pseudonymous 32-digit lowercase hex token. Never use a hardware, account or profile identifier. |
| `resumed` | 0 or 1 |
| `contracts` | Completed job mask, 0–7. Express is 1, mission is 2 and side job is 4. |
| `gun`, `upgrades` | Equipment index 0–3 and bitmask 0–2,147,483,647 |
| `shop_ms` | Shop time in milliseconds, 0–4,294,967,295 |
| `kills`, `drones`, `rides`, `grabs`, `climbs`, `dashes`, `rockets`, `rewinds`, `falls`, `perfects`, `scrap`, `reached`, `shots`, `deaths`, `purchases` | Nonnegative counts up to 10,000,000 |

HTTP 204 acknowledges a new record or an identical retry. Batches can arrive out of order. Conflicting content for an existing run and sequence returns 409 and leaves the first record intact. The intake returns 400 for invalid data, 413 for a body outside 1–32,768 bytes and 415 for an unsupported format. HTTP 429 indicates the site-wide limit of 600 accepted-format submissions per minute. HTTP 503 indicates unavailable storage. Clients can back off on 429 and 503. Requests are unauthenticated, so observations are unsuitable for rewards or competitive rankings.

Each accepted record has a UTC receipt day. The first request of a new day removes records older than the most recent 30 UTC days. Storage uses up to 256 JSON shards of 256 KiB each, plus a short rate counter, lock and temporary file. A full shard returns 503. Use a single shared filesystem and one collector installation for a given directory.

## Aggregate reports

Use Python 3.10 or later on a private copy of the shards or read them on the host. The report prints counts and metrics grouped by build, platform, difficulty and stage. It never outputs run or player tokens. A distinct token is an estimate of installations with a token, and cannot measure individual people reliably.

```sh
python3 report.py /var/lib/slipstream-telemetry --days 7
python3 report.py /var/lib/slipstream-telemetry --json
```

Delivered percentage counts `stage` and `victory` over all reported segments in that group, including departures and suspensions. A resumed run can generate additional segments. Optional counters have independent sample counts. Missing counters do not contribute zeros. The JSON report includes outcome counts, equipment, contract completions and per-metric totals, means and medians.

## Offline verification

Run from the repository root with PHP CLI and Python on the path.

```sh
python3 -B tooling/telemetry/test_telemetry.py -v
```

The tests send synthetic input directly to PHP CLI processes and use a temporary private directory. They exercise validation, redaction by field selection, concurrent retries, conflicts, storage errors, retention, rate limits and aggregate reports without opening a network connection.
