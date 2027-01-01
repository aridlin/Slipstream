<?php
declare(strict_types=1);

// S1 two-seat flight relay. Each transaction reads, applies and publishes one
// room snapshot under the same lock, including the first finish of a stage.
namespace Slipstream\Rooms;

const COUNTDOWN = 3000;
const TIMEOUT = 25000;
const REVIVE = 5;
const SHARDS = 64;
const CAPACITY = 32; // per shard
const LIMIT = 512;
const PRIVATE_NAME = '/.slipstream-rooms-v1';
const GUARD = "<?php http_response_code(404); exit; ?>\n";

final class RoomError extends \RuntimeException {}
function reject(int $status): never {
    throw new RoomError('', $status);
}

function privateDir(string $location, string $webRoot): string {
    $root = realpath($webRoot);
    if ($webRoot === '' || !$root) reject(503);
    if ($location === '') $location = rtrim(dirname($root), '/') . PRIVATE_NAME;
    if (!str_starts_with($location, '/')) reject(503);
    // Ordinarily room storage is a sibling of public_html. A jailed PHP
    // worker sees only /, so require a pre-provisioned, denied directory.
    if ($root === '/') {
        if ($location !== PRIVATE_NAME || !is_dir($location) ||
            file_get_contents($location . '/.htaccess') !== "Require all denied\n") reject(503);
    } elseif (!is_dir($location)) {
        $parent = realpath(dirname($location));
        if (!$parent || str_starts_with($parent . '/', $root . '/')) reject(503);
        if (!@mkdir($location, 0700) && !is_dir($location)) reject(503);
    }
    $dir = realpath($location);
    if (!$dir || !is_writable($dir) || (fileperms($dir) & 0077) !== 0 ||
        ($root === '/' ? $dir !== PRIVATE_NAME : str_starts_with($dir . '/', $root . '/'))) reject(503);
    return $dir;
}

// Fixed sharding bounds the file count even when old lobbies are abandoned.
// Never lock a file which is itself replaced by rename.
function change(string $file, callable $edit): string {
    $lock = fopen($file . '.lock', 'c');
    if (!$lock || !flock($lock, LOCK_EX)) reject(503);
    try {
        $state = [];
        if (is_file($file)) {
            $data = file_get_contents($file, false, null, 0, 131073);
            if ($data === false || strlen($data) > 131072 || !str_starts_with($data, GUARD)) reject(503);
            $state = json_decode(substr($data, strlen(GUARD)), true, 10, JSON_THROW_ON_ERROR);
        }
        $old = $state;
        $result = $edit($state);
        if ($old !== $state) {
            $data = GUARD . json_encode($state, JSON_THROW_ON_ERROR);
            $next = $file . '.next.php';
            if (strlen($data) > 131072 || file_put_contents($next, $data) !== strlen($data) ||
                !rename($next, $file)) reject(503);
        }
        return $result;
    } finally {
        fclose($lock);
    }
}

function limitLobby(string $root): void {
    // Limit creates and join attempts separately from authenticated input.
    $client = hash('sha256', $_SERVER['REMOTE_ADDR'] ?? 'local');
    change($root . '/rate-' . $client[0] . '.php', function (array &$rates) use ($client): string {
        $now = time();
        foreach ($rates as $key => $entry) {
            if ($entry[0] <= $now - 60) unset($rates[$key]);
        }
        if (!isset($rates[$client])) {
            if (count($rates) >= 512) reject(429);
            $rates[$client] = [$now, 0];
        }
        if (++$rates[$client][1] > 60) reject(429);
        return '';
    });
}

function roomFile(string $root, int $code): string {
    return $root . '/flights-' . ($code % SHARDS) . '.php';
}

function prune(array &$rooms, int $now): void {
    foreach ($rooms as $key => $room) {
        // A live seat may collect the disconnected state for one timeout.
        if ($room['phase'] === 'X' ? $now >= $room['until'] :
            $now - max($room['seen']) >= TIMEOUT) unset($rooms[$key]);
    }
}

function startRound(array &$r, int $now): void {
    $r['phase'] = $r['keys'][1] === '' ? 'W' : 'B';
    $r['until'] = $now + ($r['mode'] === 'S' && $r['round'] > 1 ? 1500 : COUNTDOWN);
    $r['winner'] = -1;
    $r['down'] = $r['ready'] = 0;
    $r['revived'] = $r['spent'] = $r['scrap'] = [0, 0];
    $r['pose'] = ['-', '-'];
    $r['accepted'] = [0, 0];
    $r['suits'] = [0, 0];
}

function lobby(int $code, string $token, int $seat, array $r): string {
    return implode(' ', ['S1', $code, $token, $seat, $r['mode'], $r['seed']]);
}

function create(string $root, string $mode): string {
    for ($i = 0; $i < 8; ++$i) {
        $code = random_int(100000, 999999);
        $reply = change(roomFile($root, $code), function (array &$rooms) use ($mode, $code): string {
            $now = clockMs();
            prune($rooms, $now);
            if (isset($rooms[$code]) || count($rooms) >= CAPACITY) return '';
            $token = bin2hex(random_bytes(16));
            $r = ['mode' => $mode, 'seed' => random_int(1, 4294967295),
                  'keys' => [hash('sha256', $token), ''], 'seen' => [$now, 0],
                  'seq' => [0, 0], 'score' => [0, 0], 'round' => 1, 'stage' => 1];
            startRound($r, $now);
            $rooms[$code] = $r;
            return lobby($code, $token, 0, $r);
        });
        if ($reply !== '') return $reply;
    }
    reject(503);
}

function clockMs(): int {
    return (int)floor(microtime(true) * 1000);
}

function play(array &$r, int $seat, array $p, int $now): void {
    $bit = 1 << $seat;
    $other = 1 - $seat;
    $action = $p[6];
    if ((int)$p[4] <= $r['seq'][$seat]) return;
    $r['seq'][$seat] = (int)$p[4];
    // A previous attempt can neither win this flight nor ready its next stop.
    if ((int)$p[5] !== $r['round']) return;

    $sprint = $r['mode'] === 'S';
    if (($r['phase'] === 'I' || ($sprint && $r['phase'] === 'E')) && $action === 'A') {
        $r['ready'] |= $bit;
        if ($r['ready'] === 3) {
            if ($r['phase'] === 'E') {
                // Both pilots chose a fresh contest on the very same route.
                // Keep round/sequence monotonic to reject late votes and finishes.
                $r['stage'] = 1;
                $r['score'] = [0, 0];
            } elseif ($r['winner'] !== -1) {
                $r['stage'] += $sprint ? 2 : 1;
            }
            ++$r['round'];
            startRound($r, $now);
        }
        return;
    }
    // A revive invalidates in-flight death reports and poses recorded in
    // the void. The revived pilot must first observe the new generation.
    if ($r['phase'] !== 'G' || $action === 'A' || ($r['down'] & $bit) ||
        (int)$p[8] !== $r['revived'][$seat]) return;
    $r['scrap'][$seat] = (int)$p[7];
    $r['pose'][$seat] = $p[9];
    $r['suits'][$seat] = (int)($p[10] ?? 0);
    // Distinguish the last accepted pose from the last poll. A poll
    // reaching us after a finish cannot commit a new throw.
    $r['accepted'][$seat] = (int)$p[4];
    if ($action === 'D') {
        $r['down'] |= $bit;
        if ($r['down'] === 3) $r['phase'] = 'I';
    } elseif ($action === 'F') {
        $r['winner'] = $seat;
        if ($r['mode'] === 'R' || $sprint) ++$r['score'][$seat];
        $r['phase'] = $r['stage'] === ($sprint ? 5 : 30) ? 'E' : 'I';
    } elseif ($action === 'V' && $r['mode'] === 'C' && $r['down'] === (1 << $other)
              && $r['scrap'][$seat] >= REVIVE) {
        $r['scrap'][$seat] -= REVIVE;
        $r['spent'][$seat] += REVIVE;
        $r['down'] = 0;
        ++$r['revived'][$other];
        $r['pose'][$other] = '-';
    }
}

// Anonymous distance records share the room worker's private, atomic
// storage. Only one maximum per course and route is retained. Accept
// yesterday's board for flights that cross midnight UTC.
function distanceBoard(string $root, array $p): string {
    if (count($p) !== 5) reject(400);
    foreach (array_slice($p, 1) as $value)
        if (!preg_match('/\A(?:0|[1-9][0-9]{0,9})\z/', $value)) reject(400);
    [, $day, $route, $metres, $ms] = array_map('intval', $p);
    $today = intdiv(time(), 86400);
    if (!in_array($day, [0, $today, $today - 1], true) || $route > 8 ||
        $metres > 99999999 || $ms > 2147483647 || ($ms === 0) !== ($metres === 0) ||
        10 * max(0, $metres - 6) > $ms) reject(400);
    return change($root . '/distance.php', function (array &$records) use ($day, $today, $route, $metres): string {
        foreach ($records as $date => $_)
            if ($date !== 0 && $date < $today - 1) unset($records[$date]);
        $best = $records[$day][$route] ?? 0;
        if ($metres > $best) $records[$day][$route] = $best = $metres;
        return 'D1 ' . $best;
    });
}

function relay(string $root, string $body): string {
    if (strlen($body) > LIMIT) reject(413);
    $p = explode(' ', rtrim($body, "\r\n"));
    if ($p[0] === 'D1') return distanceBoard($root, $p);
    $op = $p[1] ?? '';
    // Only a pilot who understands the short route can fill a Sprint seat.
    $canSprint = $op === 'J' && ($p[3] ?? '') === 'S';
    $suit = $op === 'P' && isset($p[10]) && preg_match('/\A[0-3]\z/', $p[10]);
    if ($p[0] !== 'S1' || count($p) !== (['C' => 3, 'J' => $canSprint ? 4 : 3, 'P' => $suit ? 11 : 10, 'L' => 4][$op] ?? 0))
        reject(400);
    if ($op === 'C') {
        if (!in_array($p[2], ['R', 'C', 'S'], true)) reject(400);
        limitLobby($root);
        return create($root, $p[2]);
    }
    if (!preg_match('/\A[0-9]{6}\z/', $p[2])) reject(400);
    if ($op === 'J') {
        limitLobby($root);
    } elseif (!preg_match('/\A[a-f0-9]{32}\z/', $p[3])) {
        reject(400);
    }
    if ($op === 'P' &&
        (!preg_match('/\A[1-9][0-9]{0,9}\z/', $p[4]) ||
         !preg_match('/\A[1-9][0-9]{0,9}\z/', $p[5]) ||
         !in_array($p[6], ['P', 'D', 'F', 'V', 'A'], true) ||
         !preg_match('/\A[0-9]{1,6}\z/', $p[7]) ||
         !preg_match('/\A[0-9]{1,10}\z/', $p[8]) ||
         !preg_match('/\A[A-Za-z0-9_,.:-]{1,380}\z/', $p[9]))) reject(400);
    $code = (int)$p[2];
    return change(roomFile($root, $code), function (array &$rooms) use ($code, $op, $p, $canSprint): string {
        $now = clockMs();
        prune($rooms, $now);
        if (!isset($rooms[$code])) reject(404);
        $r =& $rooms[$code];
        if ($op === 'J') {
            if ($r['phase'] !== 'W') reject(409);
            if ($r['mode'] === 'S' && !$canSprint) reject(426);
            $token = bin2hex(random_bytes(16));
            $r['keys'][1] = hash('sha256', $token);
            $r['seen'][1] = $now;
            startRound($r, $now);
            return lobby($code, $token, 1, $r);
        }
        $seat = array_search(hash('sha256', $p[3]), $r['keys'], true);
        if ($seat === false) reject(403);
        // The winner may leave immediately after scoring on flight 30.
        // Keep the result visible for the other pilot's next exchange.
        if (($r['phase'] !== 'E' || $r['mode'] === 'S') && $r['phase'] !== 'X' && ($op === 'L' ||
            ($r['phase'] !== 'W' && $now - min($r['seen']) >= TIMEOUT))) {
            $r['phase'] = 'X';
            $r['until'] = $now + TIMEOUT;
        }
        if ($op === 'L') return 'S1 OK';
        $r['seen'][$seat] = $now;
        if ($r['phase'] === 'B' && $now >= $r['until']) $r['phase'] = 'G';
        play($r, $seat, $p, $now);
        $peer = 1 - $seat;
        $ms = $r['phase'] === 'B' ? $r['until'] - $now : 0;
        return implode(' ', ['S1', $p[4], $r['round'], $r['stage'], $r['phase'], $ms, $r['winner'],
                             $r['down'], $r['ready'], ...$r['score'], ...$r['revived'], ...$r['spent'],
                             $r['scrap'][$peer], $r['pose'][$peer],
                             min(TIMEOUT, max(0, $now - $r['seen'][$peer])), $r['accepted'][$seat] ?? -1,
                             'SUIT1', $r['suits'][$peer] ?? 0]);
    });
}

if (PHP_SAPI !== 'cli') {
    ini_set('display_errors', '0');
    header('Content-Type: text/plain; charset=us-ascii');
    header('Cache-Control: no-store');
    header('X-Content-Type-Options: nosniff');
    header('Access-Control-Allow-Origin: *');
    header('Access-Control-Allow-Methods: POST, OPTIONS');
    header('Access-Control-Allow-Headers: Content-Type');
    try {
        $method = $_SERVER['REQUEST_METHOD'] ?? '';
        if ($method === 'OPTIONS') {
            http_response_code(204);
            return;
        }
        if ($method !== 'POST') {
            header('Allow: POST, OPTIONS');
            reject(405);
        }
        if ((int)($_SERVER['CONTENT_LENGTH'] ?? 0) > LIMIT) reject(413);
        $body = file_get_contents('php://input', false, null, 0, LIMIT + 1);
        if ($body === false) reject(400);
        umask(0077);
        $root = privateDir((string)getenv('SLIPSTREAM_ROOM_DIR'), $_SERVER['DOCUMENT_ROOT'] ?? '');
        echo relay($root, $body);
    } catch (RoomError $error) {
        if ($error->getCode() === 429) header('Retry-After: 1');
        http_response_code($error->getCode());
    } catch (\Throwable $error) {
        http_response_code(503);
    }
}
