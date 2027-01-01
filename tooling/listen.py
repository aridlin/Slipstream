"""Print and verify matched-level listening pairs from work/audition.
Usage: python3 tooling/listen.py BEFORE_DIR AFTER_DIR OUTPUT_DIR
Only FFmpeg reads or edits sample data. One constant gain per take.
"""
import json
from pathlib import Path
import subprocess
import sys

before, after, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
def run(*a):
    return subprocess.run(['ffmpeg', '-hide_banner', '-nostdin', '-y', *a],
                          stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, check=True).stderr
def source(p):
    return (['-f','f32le','-ar','48000','-ac','2'] if p.suffix == '.f32' else []) + ['-i', str(p)]
def measure(p):
    result = run(*source(p), '-af', 'loudnorm=I=-21:TP=-2:LRA=14:print_format=json', '-f','null','-')
    levels = json.loads(result[result.rfind('{'):result.rfind('}')+1])
    return float(levels['input_i']), float(levels['input_tp'])

report = {}
for src in sorted(before.glob('*.f32')):
    name = src.stem
    other = after / src.name
    assert src.stat().st_size == other.stat().st_size
    takes = [src, other]
    levels = [measure(x) for x in takes]
    goal = min(-21., *(lufs - peak - 2 for lufs, peak in levels))
    final, paths = [], []
    for p, (lufs, peak), suffix in zip(takes, levels, ['before','after']):
        dst = out / (name + '-' + suffix + '.flac')
        run(*source(p), '-af', 'volume=%.3fdB'%(goal-lufs), '-c:a','flac','-sample_fmt','s32',str(dst))
        final.append(measure(dst))
        paths.append(dst)
    assert abs(final[0][0] - final[1][0]) <= .21 and max(p for _,p in final) <= -1.85, final
    report[name] = dict(raw=levels, rendered=final)
    print(name, final, flush=True)
    run(*source(paths[0]), *source(paths[1]), '-filter_complex','[0:a][1:a]concat=n=2:v=0:a=1',
        '-c:a','flac', '-sample_fmt','s32', str(out/(name+'-AB.flac')))
(out/'levels.json').write_text(json.dumps(report,indent=2)+'\n')
