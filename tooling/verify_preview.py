#!/usr/bin/env python3
"""Check the profile names and transport boundary in built 0.95 previews."""
from pathlib import Path
import subprocess
import sys


def verify(executable):
    from verify_assets import verify as check_assets
    check_assets(executable)
    data = executable.read_bytes()
    windows = data.startswith(b'MZ')
    if not windows and not data.startswith(b'\x7fELF'):
        raise ValueError(f'Unsupported executable format in {executable}')
    for marker in ('Slipstream-095-test', 'Slipstream-095-test-story', 'Slipstream-095-test-preview',
                   'Slipstream 0.95 playtest (offline)'):
        if marker.encode() not in data:
            raise ValueError(f'Missing playtest marker {marker}')
    for marker in ('SLIPSTREAM-UPDATE-1', 'https://aridlin.pl/slipstream/'):
        if any(marker.encode(codec) in data for codec in ('utf-8', 'utf-16le')):
            raise ValueError(f'Live service marker in preview: {marker}')
    if windows:
        for resource in ('0.95.0.0', 'Offline playtest', 'Slipstream-playtest.exe'):
            if resource.encode('utf-16le') not in data:
                raise ValueError(f'Missing Windows preview resource {resource}')
        table = subprocess.check_output(['x86_64-w64-mingw32-objdump', '-p', executable], text=True)
        for line in table.splitlines():
            if 'DLL Name:' in line and line.split()[-1].lower() in (
                    'winhttp.dll', 'wininet.dll', 'ws2_32.dll', 'sdl2.dll'):
                raise ValueError(f'Unexpected DLL in offline preview: {line.strip()}')
    elif b'SLIPSTREAM_LAN_ROOM' not in data or b'Slipstream 0.95 playtest (LAN)' not in data:
        raise ValueError('Linux preview is missing the LAN launcher')
    print(f'{executable} passed static preview checks')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Pass the Linux or Windows preview executable.')
    for path in sys.argv[1:]:
        verify(Path(path))
