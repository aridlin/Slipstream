"""Build the three embedded sample banks and lossless mesh streams."""
import lzma
from pathlib import Path
import struct
import subprocess
import sys

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for name in ('airframes', 'rig', 'threats', 'transport'):
    raw = Path(f'assets/{name}.bin').read_bytes()
    (out / f'{name}.xz').write_bytes(struct.pack('<I', len(raw)) + lzma.compress(raw))

# Encode isolated samples together with short silent guards so the codec
# never bleeds one note into the next. Keep exact 32 kHz sample offsets.
with (out / 'samples.inc').open('w') as header:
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
