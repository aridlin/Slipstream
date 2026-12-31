<?php
declare(strict_types=1);

// Public intake for one Slipstream flight segment. Requires PHP 8.1+ and
// a private directory on a local filesystem. No sessions or database driver.
namespace Slipstream;

const ENDPOINT = '/slipstream/telemetry/';
const BODY_LIMIT = 32768;
const SHARD_LIMIT = 262144; // 256 shards, at most 64 MiB of observations.
const RETENTION_DAYS = 30;
// For a host whose PHP root is exactly the site root, require two
// independent guards. Apache blocks the folder and PHP never serves data.
const VAULT = '/.slipstream-telemetry';
const PREFIX = "<?php http_response_code(404); exit; ?>\n";
function suffix(string $dir): string {
    return $dir === VAULT ? '.php' : '.json';
}
const PER_MINUTE = 600;

final class InvalidBatch extends \Exception {}

function decode(string $body): array {
    $data = json_decode($body, true, 4, JSON_THROW_ON_ERROR);
    $required = ['schema','game','platform','run','seq','stage','difficulty','outcome','active_ms'];
    $numbers = [
        'seq' => 10000000, 'difficulty' => 2, 'stage' => 30, 'resumed' => 1,
        'contracts' => 7, 'gun' => 3, 'upgrades' => 2147483647,
        'active_ms' => 4294967295, 'shop_ms' => 4294967295,
    ];
    foreach (['kills','drones','rides','grabs','climbs','dashes','rockets','rewinds','falls',
              'perfects','scrap','reached','shots','deaths','purchases'] as $name) {
        $numbers[$name] = 10000000;
    }
    // A flat object with only plain ASCII labels and numbers. json_decode
    // alone silently accepts repeated keys, so check the wire count too.
    if (!is_array($data) || str_contains($body, '\\') ||
        preg_match_all('/"[a-z_]+"\s*:/', $body) !== count($data) ||
        array_diff($required, array_keys($data)) ||
        array_diff(array_keys($data), $required, ['player'], array_keys($numbers))) {
        throw new InvalidBatch();
    }
    foreach ($numbers as $name => $max) {
        if (array_key_exists($name, $data) &&
            (!is_int($data[$name]) || $data[$name] < 0 || $data[$name] > $max)) {
            throw new InvalidBatch();
        }
    }
    foreach (['run','player'] as $name) {
        if (array_key_exists($name, $data) &&
            (!is_string($data[$name]) || !preg_match('/^[0-9a-f]{32}$/D', $data[$name]))) {
            throw new InvalidBatch();
        }
    }
    if ($data['schema'] !== 1 || $data['stage'] < 1 ||
        !is_string($data['game']) || strlen($data['game']) > 32 ||
        !preg_match('/^v?[0-9]+\.[0-9]+\.[0-9]+(?:[-+][A-Za-z0-9.-]+)?$/D', $data['game']) ||
        !in_array($data['platform'], ['linux','windows'], true) ||
        !in_array($data['outcome'], ['stage','victory','defeat','leave','retry','suspend'], true)) {
        throw new InvalidBatch();
    }
    ksort($data);
    return $data;
}

function readFileData(string $path): array {
    if (!is_file($path)) {
        return [];
    }
    $raw = file_get_contents($path, false, null, 0, SHARD_LIMIT + 1);
    if ($raw === false || strlen($raw) > SHARD_LIMIT) {
        throw new \RuntimeException();
    }
    if (str_ends_with($path, '.php')) {
        if (!str_starts_with($raw, PREFIX)) {
            throw new \RuntimeException();
        }
        $raw = substr($raw, strlen(PREFIX));
    }
    $rows = json_decode($raw, true, 6, JSON_THROW_ON_ERROR);
    if (!is_array($rows)) {
        throw new \RuntimeException();
    }
    return $rows;
}

function replaceFile(string $path, array $rows): void {
    $body = json_encode($rows, JSON_THROW_ON_ERROR) . "\n";
    if (str_ends_with($path, '.php')) {
        $body = PREFIX . $body;
    }
    if (strlen($body) > SHARD_LIMIT) {
        throw new \RuntimeException();
    }
    // One writer holds the directory lock. A fixed sibling temporary
    // filename bounds orphaned data even after an interrupted request.
    $tmp = dirname($path) . '/.pending' . suffix(dirname($path));
    if (file_put_contents($tmp, $body) !== strlen($body) || !rename($tmp, $path)) {
        @unlink($tmp);
        throw new \RuntimeException();
    }
}

function retained(array $rows, int $day): array {
    return array_values(array_filter($rows, fn($row) => $row['day'] > $day - RETENTION_DAYS));
}

function prune(string $dir, int $day): void {
    foreach (glob($dir . '/leg-[0-9a-f][0-9a-f]' . suffix($dir)) as $path) {
        $rows = readFileData($path);
        $keep = retained($rows, $day);
        if (count($keep) !== count($rows)) {
            replaceFile($path, $keep);
        }
    }
}

// One directory-wide file lock serializes short read/replace transactions
// across PHP workers. The optional CLI prune shares the same lock.
function commit(string $dir, ?array $batch, int $now): int {
    $mask = umask(0077);
    $lock = null;
    try {
        $lock = fopen($dir . '/.lock', 'c');
        if (!$lock || !flock($lock, LOCK_EX)) {
            return 503;
        }
        $minute = intdiv($now, 60);
        $day = intdiv($now, 86400);
        $meta = $dir . '/limits' . suffix($dir);
        $state = readFileData($meta);
        if ($batch === null || ($state['day'] ?? -1) !== $day) {
            prune($dir, $day);
        }
        if ($batch === null) {
            return 204;
        }
        $count = ($state['minute'] ?? -1) === $minute ? $state['count'] : 0;
        if ($count >= PER_MINUTE) {
            return 429;
        }
        replaceFile($meta, ['minute'=>$minute, 'count'=>$count+1, 'day'=>$day]);
        $slot = substr(hash('sha256', $batch['run'] . ':' . $batch['seq']), 0, 2);
        $path = $dir . '/leg-' . $slot . suffix($dir);
        $rows = readFileData($path);
        foreach ($rows as $record) {
            $old = $record['batch'];
            if ($old['run'] === $batch['run'] && $old['seq'] === $batch['seq']) {
                return $old === $batch ? 204 : 409;
            }
        }
        $rows[] = ['day'=>$day, 'batch'=>$batch];
        replaceFile($path, $rows);
        return 204;
    } catch (\Throwable) {
        return 503;
    } finally {
        if (is_resource($lock)) {
            fclose($lock);
        }
        umask($mask);
    }
}

function privateDir(string $location, string $webRoot): ?string {
    if (!str_starts_with($location, '/')) {
        return null;
    }
    $dir = realpath($location);
    $root = $webRoot !== '' ? realpath($webRoot) : false;
    $jailed = $root === '/' && $dir === VAULT &&
        file_get_contents(VAULT . '/.htaccess') === "Require all denied\n";
    if (!$dir || !is_dir($dir) || !is_writable($dir) || (fileperms($dir) & 0077) !== 0 ||
        ($webRoot !== '' && !$root) ||
        (!$jailed && $root && str_starts_with($dir . '/', rtrim($root, '/') . '/')) ||
        str_starts_with($dir . '/', __DIR__ . '/')) {
        return null;
    }
    return $dir;
}

function intake(array $headers, string $body, string $location, int $now): int {
    if (($headers['REQUEST_URI'] ?? '') !== ENDPOINT) {
        return 404;
    }
    if (($headers['REQUEST_METHOD'] ?? '') !== 'POST') {
        return 405;
    }
    $mime = strtolower(trim(explode(';', $headers['CONTENT_TYPE'] ?? '')[0]));
    if ($mime !== 'application/json' || isset($headers['HTTP_CONTENT_ENCODING']) ||
        isset($headers['HTTP_TRANSFER_ENCODING'])) {
        return 415;
    }
    if ($body === '' || strlen($body) > BODY_LIMIT) {
        return 413;
    }
    if (($headers['CONTENT_LENGTH'] ?? '') !== (string)strlen($body)) {
        return 400;
    }
    try {
        $batch = decode($body);
    } catch (InvalidBatch | \JsonException) {
        return 400;
    }
    $dir = privateDir($location, $headers['DOCUMENT_ROOT'] ?? '');
    return $dir ? commit($dir, $batch, $now) : 503;
}

if (PHP_SAPI !== 'cli') {
    ini_set('display_errors', '0');
    header('Cache-Control: no-store');
    $status = 503;
    try {
        $body = file_get_contents('php://input', false, null, 0, BODY_LIMIT + 1);
        if ($body !== false) {
            $location = (string)getenv('SLIPSTREAM_TELEMETRY_DIR');
            if ($location === '' && ($_SERVER['DOCUMENT_ROOT'] ?? '') === '/') {
                $location = VAULT;
            }
            $status = intake($_SERVER, $body, $location, time());
        }
    } catch (\Throwable) {
        // Never echo errors, paths, request headers or data to the client.
    }
    if ($status === 405) {
        header('Allow: POST');
    }
    if ($status === 429) {
        header('Retry-After: 60');
    }
    http_response_code($status);
} elseif (realpath($argv[0] ?? '') === __FILE__) {
    $dir = privateDir((string)getenv('SLIPSTREAM_TELEMETRY_DIR'), '');
    if (($argv[1] ?? '') !== '--prune' || !$dir) {
        fwrite(STDERR,"Set SLIPSTREAM_TELEMETRY_DIR to a private 0700 directory and use --prune.\n");
        exit(2);
    }
    exit(commit($dir, null, time()) === 204 ? 0 : 1);
}
