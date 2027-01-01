"""Build the three embedded sample banks and lossless mesh streams."""
import json
import lzma
import re
from pathlib import Path
import struct
import subprocess
import sys

# Raw updates and combined Rookfall executables replace only one file.
# Store the same notices as the installation packages in the game itself.
credits = ['Slipstream recording credits']
for folder in ('audio', 'band'):
    directory = Path('assets', folder)
    documents = sorted(directory.glob('*.txt'), key=lambda p: (p.name != 'SOURCES.txt', p.name))
    notices = '\n\n'.join(f'{p.as_posix()}\n\n{p.read_text(encoding="utf-8").strip()}' for p in documents)
    # Older cut sheets use a bank identifier in place of a .pcm filename.
    listed = set(re.findall(r'(?m)^([a-z][a-z0-9_]+)\s', notices))
    listed.update(re.findall(r'\b([a-z][a-z0-9_]+)\.pcm\b', notices))
    missing = sorted(p.name for p in directory.glob('*.pcm') if p.stem not in listed)
    if missing:
        raise ValueError(f'Missing {folder} recording credits for {missing}')
    credits.append(notices)

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for name in ('airframes', 'rig', 'threats', 'transport'):
    raw = Path(f'assets/{name}.bin').read_bytes()
    (out / f'{name}.xz').write_bytes(struct.pack('<I', len(raw)) + lzma.compress(raw))

# Encode isolated samples together with short silent guards so the codec
# never bleeds one note into the next. Keep exact 32 kHz sample offsets.
with (out / 'samples.inc').open('w', encoding='utf-8') as header:
    header.write('inline constexpr char recordingCredits[] =\n')
    for line in '\n\n'.join(credits).splitlines():
        header.write(json.dumps(line + '\n', ensure_ascii=False) + '\n')
    header.write(';\n')
    for folder, name, channels, rate in [('band', 'notes', 1, '80k'),
                                          ('audio', 'effects', 1, '96k'),
                                          ('audio', 'air', 2, '128k')]:
        wave = bytearray()
        for path in sorted(Path('assets', folder).glob('*.pcm')):
            if (path.stem == 'wind') != (channels == 2):
                continue
            data = path.read_bytes()
            stride = 2 * channels
            assert len(data) % stride == 0
            wave += bytes(1280 * stride)
            ident = f'{folder}_{path.stem}'
            header.write(f'inline constexpr Span {ident}{{{name}, {len(wave)//stride}, {len(data)//stride}}};\n')
            wave += data
        wave += bytes(1280 * stride)
        stream = subprocess.run(['ffmpeg', '-v', 'error', '-nostdin', '-f', 's16le', '-ar', '32000',
             '-ac', str(channels), '-i', 'pipe:0', '-map_metadata', '-1', '-ar', '48000', '-c:a',
             'libopus', '-b:a', rate, '-vbr', 'constrained', '-bitexact', '-f', 'opus', 'pipe:1'],
             input=wave, capture_output=True)
        if stream.returncode:
            raise RuntimeError(stream.stderr.decode())
        (out / f'{name}.opus').write_bytes(stream.stdout)
