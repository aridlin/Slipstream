# Measure only with loudnorm. Write lossless FLAC from the untouched PCM using a
# constant per-file gain, without limiting, dynamic normalization or speed changes.
import csv
import hashlib
import json
from pathlib import Path
import subprocess

F = ["ffmpeg", "-nostdin", "-hide_banner", "-y", "-threads", "1",
     "-filter_threads", "1", "-filter_complex_threads", "1"]
versions = ("c130a3d", "8386ab9")
output = Path("captures")
output.mkdir(exist_ok=True)


def read(path):
    fmt = ["-f", "f32le", "-ar", "48000", "-ac", "2"] if path.suffix == ".f32" else []
    return fmt + ["-i", path]


def stats(path):
    args = read(path) + ["-af", "loudnorm=I=-20:TP=-2:LRA=11:print_format=json", "-f", "null", "-"]
    text = subprocess.run(F + args, check=True, stderr=subprocess.PIPE, text=True).stderr
    result = json.loads(text[text.rindex("{"):text.rindex("}") + 1])
    return float(result["input_i"]), float(result["input_tp"])


def encode(params, dest):
    subprocess.run(F + ["-v", "error"] + params + ["-c:a", "flac", "-sample_fmt", "s32",
                   "-bits_per_raw_sample", "24", dest], check=True)


def compare(tag, report):
    raw = [Path("raw", v + "-" + tag + ".f32") for v in versions]
    if raw[0].stat().st_size != raw[1].stat().st_size:
        raise ValueError("unequal durations")
    measured = [stats(item) for item in raw]
    target = min(-18, *(i - p - 2 for i, p in measured))
    paths = []
    for path, (i, p) in zip(raw, measured):
        dest = output / (path.stem + ".flac")
        gain = target - i
        for _ in range(3):
            encode(read(path) + ["-af", f"volume={gain:.3f}dB"], dest)
            actual, true_peak = stats(dest)
            if abs(target - actual) < .07 and true_peak <= -1.7:
                break
            gain += target - actual
        else:
            raise ValueError(f"{path} {actual=} {target=} {true_peak=}")
        print(path.stem, f"{actual:.2f} LUFS  {true_peak:.2f} dBTP")
        report.writerow([dest.name, path.stat().st_size // 8, i, p, round(gain, 3),
                         actual, true_peak, hashlib.sha256(path.read_bytes()).hexdigest()])
        paths.append(dest)
    # A then B. The 600 ms space between takes is the only added material.
    encode(read(paths[0]) + read(paths[1]) + [
        "-filter_complex", "[0:a]apad=pad_len=28800[p];[p][1:a]concat=n=2:v=0:a=1[a]",
        "-map", "[a]"], output / (tag + "-AB.flac"))


with open(output / "measurements.csv", "w", newline="") as file:
    report = csv.writer(file)
    report.writerow(["file", "frames", "raw_LUFS", "raw_dBTP", "gain_dB", "LUFS", "dBTP", "raw_SHA256"])
    for scene in ("rewind", "clearing", "front"):
        for mix in ("fx", "score"):
            compare(scene + "-" + mix, report)
