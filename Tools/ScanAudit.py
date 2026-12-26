"""Read-only Ward scan audit. Prints JSON and never modifies the input photographs.

Check all texels touched at source-row centres by each continuous U interval.
Intermediate source rows use linear interpolation of the UV boundary. The
filter envelope additionally covers either adjacent row for potential bilinear
bleed. GPU sampling, mips and the fitted collar remain outside this test.
Existing profile rows above the collar in the image are the fallback head.
"""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path
import re
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SIZE = 1254
LIMITS = ((0, 800), (230, 750), (230, 750), (570, 1240), (570, 1240))
NAMES = ("torso", "sleeve1", "sleeve2", "leg1", "leg2")
ROW = re.compile(r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\},?")


def profiles(path):
    rows = defaultdict(list)
    for line in path.read_text(encoding="utf8").splitlines():
        if not line.lstrip().startswith("{"):
            continue
        m = ROW.fullmatch(line.strip())
        if m is None:
            raise ValueError(f"Malformed profile row: {line}")
        job, section, y, a, b, c, d = map(int, m.groups())
        if not (0 <= job < 3 and 0 <= section < len(LIMITS)):
            raise ValueError(f"Invalid profile group: {line}")
        if not (0 <= y < SIZE and 0 <= a < b <= SIZE and 0 <= c < d <= SIZE):
            raise ValueError(f"Invalid profile bounds: {line}")
        lo, hi = LIMITS[section]
        if lo <= y <= hi:
            group = rows[job, section]
            if group and group[-1][0] >= y:
                raise ValueError(f"Profile rows out of order: {line}")
            group.append((y, a, b, c, d))
    if len(rows) != 3 * len(LIMITS) or any(len(group) < 2 for group in rows.values()):
        raise ValueError("Incomplete Ward body profiles")
    return rows


def pads(path, rows):
    corrections = {}
    text = path.read_text(encoding="utf8").split("constexpr FRow Pads[]=", 1)[-1].split("};", 1)[0]
    for line in text.splitlines():
        if line.strip() in ("{", ""):
            continue
        match = re.fullmatch(r"\{(\d+),(\d+),(\d+),([01]),(\d+),(\d+)\},?", line.strip())
        if match is None:
            raise ValueError(f"Malformed scan inset: {line}")
        job, section, y, back, left, right = map(int, match.groups())
        key = job, section, y, back
        if (key in corrections or (section == 0 and y == 200) or
                not any(row[0] == y for row in rows.get((job, section), ()))):
            raise ValueError(f"Invalid scan inset: {line}")
        corrections[key] = (left, right)
    if not corrections:
        raise ValueError("Missing scan inset table")
    return corrections


def magenta(rgb):
    # 明るい赤紫の背景を検出。肌色や制服の赤い刺繍は対象にしない。
    r, g, b = rgb
    return min(r, b) > 165 and min(r, b) - g >= 80


def span(a, b):
    # AnatomySection の通常UV。x方向の両端は sin(angle) = ±1 で到達する。
    edge = min(6.0, (b - a) * 0.32)
    return a + edge, b - edge


def texel_bounds(lo, hi):
    # x+0.5 がテクセル中央。左右端に寄与する隣接テクセルも含める。
    if not 0.5 <= lo <= hi <= SIZE - 0.5:
        raise ValueError(f"UV outside the scan: {lo}..{hi}")
    return math.floor(lo - 0.5 + 1e-8), math.ceil(hi - 0.5 - 1e-8)


def intervals(group, back, job=0, section=0, corrections=None):
    previous = None
    for y, a, b, c, d in group:
        lo, hi = span(c, d) if back else span(a, b)
        if corrections:
            left, right = corrections.get((job, section, y, int(back)), (0, 0))
            lo += left
            hi -= right
        if previous:
            y0, l0, h0 = previous
            for mid in range(y0 + 1, y):
                t = (mid - y0) / (y - y0)
                yield "interpolated", mid, l0 + (lo - l0) * t, h0 + (hi - h0) * t
        yield "authored", y, lo, hi
        previous = y, lo, hi


def count_interval(pixels, y, lo, hi):
    x0, x1 = texel_bounds(lo, hi)
    keyed = [x for x in range(x0, x1 + 1) if magenta(pixels[x, y])]
    return x1 - x0 + 1, keyed


def filtered(boundaries):
    # 二次元の線形補間で隣行の端が混入する可能性も、保守的な範囲として記録する。
    for i, (mode, y, lo, hi) in enumerate(boundaries):
        yield mode, y, lo, hi
        neighbours = boundaries[max(0, i - 1):i + 2]
        yield "filterEnvelope", y, min(r[2] for r in neighbours), max(r[3] for r in neighbours)


def scan(image, job, rows, corrections):
    if image.size != (SIZE, SIZE):
        raise ValueError(f"Scan{job}.png should be {SIZE} by {SIZE}")
    # Pillow の読み取り専用アクセス。画像の上書きや補正を行わない。
    rgb = image if image.mode == "RGB" else image.convert("RGB")
    pixels = rgb.load()
    report = {}
    for section, name in enumerate(NAMES):
        result = {mode: dict(spans=0, texels=0, keyed=0, hits=[])
                  for mode in ("authored", "interpolated", "filterEnvelope")}
        for back in (False, True):
            bounds = list(intervals(rows[job, section], back, job, section, corrections))
            for mode, y, lo, hi in filtered(bounds):
                if section == 0 and y == 200:
                    continue  # 共有カラーの特殊なサンプリングは別の検査で扱う。
                count, keyed = count_interval(pixels, y, lo, hi)
                bucket = result[mode]
                bucket["spans"] += 1
                bucket["texels"] += count
                bucket["keyed"] += len(keyed)
                if keyed:
                    bucket["hits"].append(dict(side="back" if back else "front", y=y,
                                               count=len(keyed), firstX=keyed[0], lastX=keyed[-1]))
        report[name] = result
    return report


def audit(root=ROOT, *, original=False):
    rows = profiles(root / "Source/Ward/Profiles.inl")
    corrections = {} if original else pads(root / "Source/Ward/WardScan.h", rows)
    scans = {}
    for job in range(3):
        with Image.open(root / "Art" / f"Scan{job}.png") as image:
            scans[f"Scan{job}"] = scan(image, job, rows, corrections)
    totals = {}
    for mode in ("authored", "interpolated", "filterEnvelope"):
        totals[mode] = {key: sum(group[mode][key] for data in scans.values() for group in data.values())
                        for key in ("spans", "texels", "keyed")}
    return dict(totals=totals, scans=scans, collarRowExcluded=200, insetRows=len(corrections),
                gpuFilteringVerified=False, visualReviewRequired=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--original", action="store_true",
                        help="compare with ordinary horizontal padding before the targeted insets")
    args = parser.parse_args()
    try:
        report = audit(args.root, original=args.original)
    except (OSError, ValueError) as error:
        print(json.dumps({"error": str(error)}, ensure_ascii=False))
        return 2
    print(json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True))
    return int(any(mode["keyed"] for mode in report["totals"].values()))


if __name__ == "__main__":
    sys.exit(main())
