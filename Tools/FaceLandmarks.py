"""Measure geometric proxies on the unposed Ward Head.bin surface in centimetres.

The probes follow Ward's original reference axes and the same outer-face index
range as the expression solver. They do not infer anatomical landmarks from a
photo. A missing or ambiguous extremum is recorded as unavailable, never zero.
"""
import argparse
from bisect import bisect_left, bisect_right
import json
from pathlib import Path

from MeshAudit import read_head

ROOT = Path(__file__).resolve().parents[1]


def raster(points, triangles, columns, heights, *, ear=0):
    # 正面は+Y、左右の耳では±X側から直交投影。複数の面が重なるときは最前面を採用。
    grid = [[None for _ in columns] for _ in heights]
    for triangle in triangles:
        if ear:
            coords = [(points[i][1], points[i][2], ear * points[i][0]) for i in triangle]
        else:
            coords = [(points[i][0], points[i][2], points[i][1]) for i in triangle]
        (u, z, d), (v, h, e), (w, k, f) = coords
        if max(d, e, f) < 5. or max(z, h, k) < heights[0] or min(z, h, k) > heights[-1]:
            continue
        lo = bisect_left(columns, min(u, v, w) - 1.e-8)
        hi = bisect_right(columns, max(u, v, w) + 1.e-8)
        det = (v-u)*(k-z) - (w-u)*(h-z)
        if lo >= hi or abs(det) < 1.e-10:
            continue
        start = bisect_left(heights, min(z, h, k) - 1.e-8)
        stop = bisect_right(heights, max(z, h, k) + 1.e-8)
        for j in range(start, stop):
            dz = heights[j]-z
            for i in range(lo, hi):
                dx = columns[i]-u
                b = (dx*(k-z) - dz*(w-u)) / det
                c = ((v-u)*dz - (h-z)*dx) / det
                if min(b, c, 1.-b-c) < -1.e-8:
                    continue
                value = d + (e-d)*b + (f-d)*c
                if value >= 5. and (grid[j][i] is None or value > grid[j][i]):
                    grid[j][i] = value
    return grid


def unavailable(reason):
    return {"available": False, "reason": reason}


def crest(columns, heights, grid, centre_only=False):
    # 同一の高さで両端を結ぶ直線からの突き出しを測り、半値幅を線形補間する。
    best = None
    for z, line in zip(heights, grid):
        if None in line:
            continue
        rise = [d-line[0]-(line[-1]-line[0])*(x-columns[0])/(columns[-1]-columns[0])
                for x, d in zip(columns, line)]
        peak = max(range(len(rise)), key=rise.__getitem__)
        if (centre_only and abs(columns[peak]) > 1.) or rise[peak] < 1.e-4:
            continue
        if best is not None and best["projectionCm"] >= rise[peak]:
            continue
        half = rise[peak]*.5
        ends = []
        for step in (-1, 1):
            i = peak
            while rise[i] > half:
                i += step
            prev = i-step
            t = (half-rise[i])/(rise[prev]-rise[i])
            ends.append(columns[i]+t*(columns[prev]-columns[i]))
        best = dict(available=True, heightCm=z, axisPeakCm=columns[peak],
                    outerDepthCm=line[peak], projectionCm=rise[peak],
                    halfHeightWidthCm=ends[1]-ends[0])
    return best or unavailable("No complete, raised cross section in probe window")


def lip_section(x, heights, line):
    # 開口・歯・舌の測定ではなく、中央付近の唇の上下の山の距離を記録する。
    if None in line:
        return dict(xCm=x, **unavailable("Incomplete lip surface"))
    top = max((i for i, z in enumerate(heights) if 153.60 <= z <= 154.50), key=line.__getitem__)
    bottom = max((i for i, z in enumerate(heights) if 152.50 <= z <= 153.40), key=line.__getitem__)
    middle = min(range(bottom, top+1), key=line.__getitem__)
    if (line[top]-line[middle] < 1.e-4 or line[bottom]-line[middle] < 1.e-4 or
            line[top] < line[top+1] or line[bottom] < line[bottom-1]):
        return dict(xCm=x, **unavailable("Two distinct lip crests not resolved"))
    return dict(xCm=x, available=True, upperZCm=heights[top], lowerZCm=heights[bottom],
                crestSpacingCm=heights[top]-heights[bottom],
                upperProjectionCm=line[top]-line[middle], lowerProjectionCm=line[bottom]-line[middle])


def measure(points, faces):
    # 顔本体の範囲だけを使用し、眼球と別パーツを除外する。
    triangles = [t for t in faces if max(t) < 5999 and min(points[i][2] for i in t) > 145.5]
    if not triangles:
        raise ValueError("No usable Ward head triangles")
    nx = [i/10 for i in range(-24, 25)]
    nz = [i/10 for i in range(1555, 1601)]
    nose = crest(nx, nz, raster(points, triangles, nx, nz), centre_only=True)
    lx = [-.6, 0., .6]
    lz = [i/20 for i in range(3040, 3101)]
    lips = [lip_section(x, lz, line) for x, line in zip(lx, zip(*raster(points, triangles, lx, lz)))]
    ey = [i/10 for i in range(-45, 46)]
    ez = [i/10 for i in range(1550, 1631)]
    ears = {name: crest(ey, ez, raster(points, triangles, ey, ez, ear=side))
            for side, name in ((-1, "negativeX"), (1, "positiveX"))}
    both_ears = all(item["available"] for item in ears.values())
    return {"space": "Head.bin reference mesh in cm, before portrait transforms and animation",
            "probe": "Nose axis X and depth Y. Ear axis Y and outward depth ±X. Lip crests sampled along Z.",
            "resolutionCm": {"noseAndEars": .1, "lipVertical": .05},
            "nose": nose, "lipSections": lips, "ears": ears,
            "earPeakSpanXCm": sum(item["outerDepthCm"] for item in ears.values()) if both_ears else None,
            "coverageComplete": nose["available"] and both_ears and all(item["available"] for item in lips),
            "visualReviewRequired": True, "geometryModified": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("head", type=Path, nargs="?", default=ROOT/"Content/WardData/Head.bin")
    args = parser.parse_args()
    # Windowsの標準出力がCP932の場合も、JSONを読み出せるようASCIIで出力する。
    print(json.dumps(measure(*read_head(args.head)), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
