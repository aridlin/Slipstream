"""Make loudness-matched A/Bs from the actual mixer output. No sound synthesis."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys


def ffmpeg(*args):
    return subprocess.run(['ffmpeg', '-hide_banner', '-y', *args], capture_output=True, check=True)


def measure(source, filters=''):
    data = ffmpeg(*source, '-af', filters + 'loudnorm=I=-23:TP=-1:print_format=json',
                  '-f', 'null', '-').stderr.decode()
    return json.loads(re.search(r'{[^{}]*}', data)[0])


def pair(stem):
    cmd, channels = [], []
    for side in ('before', 'after'):
        path = stem.with_name(stem.name + '-' + side + '.f32')
        assert path.stat().st_size == 3 * 48000 * 2 * 4
        source = ['-f', 'f32le', '-ar', '48000', '-ac', '2', '-i', path]
        gain = -23. - float(measure(source)['input_i'])
        chain = f'volume={gain:.2f}dB,afade=t=in:st=0:d=0.012,afade=t=out:st=2.988:d=0.012'
        final = measure(source, chain + ',')
        peak, level = float(final['input_tp']), float(final['input_i'])
        print(path.name, level, 'LUFS', peak, 'dBTP')
        assert peak < -.4 and abs(level + 23) < .1
        cmd.extend(source)
        channels.append(chain)
    left, right = channels
    graph = f'[0:a]{left},apad=pad_dur=0.5[l];[1:a]{right}[r];[l][r]concat=v=0:a=1:n=2[m]'
    out = stem.with_suffix('.flac')
    ffmpeg(*cmd, '-filter_complex', graph, '-map', '[m]', '-ar', '48000',
           '-c:a', 'flac', '-sample_fmt', 's16', out)
    return out


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    clips = [pair(folder / f'lesson-{i}-{mix}') for i in range(8) for mix in ('score', 'effects')]
    (folder / 'SHA256SUMS').write_text(''.join(
        hashlib.sha256(path.read_bytes()).hexdigest() + '  ' + path.name + '\n' for path in clips))
