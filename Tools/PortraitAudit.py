"""Check the real portrait UV strips and the collar interpolation against the uploaded scans."""
from pathlib import Path
import json
import math
import re
from PIL import Image
from ScanAudit import ROOT, profiles, magenta

SCANS=(0,8,2,5,6,9)

def sweep(pixels, spans, width):
    samples=keyed=0
    for (y,a,b),(next_y,l,r) in zip(spans,spans[1:]):
        if next_y<y:raise ValueError("Portrait mapping goes backwards")
        for mid in range(y,next_y+1):
            t=(mid-y)/(next_y-y) if next_y!=y else 0.
            left=math.floor(a+(l-a)*t-.5+1.e-8)
            right=math.ceil(b+(r-b)*t-.5-1.e-8)
            if not 0<=left<=right<width:raise ValueError("UV out of bounds")
            samples+=right-left+1
            keyed+=sum(magenta(pixels[x,mid]) for x in range(left,right+1))
    return samples,keyed

def join_deltas(pixels,front,back):
    # 同じ接合点は前面の左と背面の右、前面の右と背面の左を組にする。
    # 原画の8ビット値で比較し、UEの色空間・フィルタや照明は評価しない。
    y,left,right=front
    v,reverse_left,reverse_right=back
    return [max(abs(a-b) for a,b in zip(pixels[x,y],pixels[u,v]))
            for x,u in ((left,reverse_right),(right,reverse_left))]


def audit(root=ROOT):
    folder=root/"Source"/"Ward"
    data=(folder/"PortraitUV.inl").read_text(encoding="utf8")
    rows=[tuple(map(int,m)) for m in re.findall(r"{(\d+),(\d+),(\d+),(\d+),(\d+)}",data)]
    if len(rows)!=780:raise ValueError("Expected exactly six profiles")
    header=(folder/"WardSeam.h").read_text(encoding="utf8")
    bands=[tuple(map(int,m)) for m in re.findall(r"{(\d+),(\d+),(\d+)}",header.split("constexpr Strip Neck")[1].split("};")[0])]
    if len(bands)!=6:raise ValueError("Missing neck bands")
    body=profiles(folder/"Profiles.inl")
    results={}
    edges=[]
    for portrait,scan in enumerate(SCANS):
        with Image.open(root/"Art"/f"Scan{scan}.png") as im:
            w,h=im.size
            if im.size!=((1254,1254) if portrait in (0,2) else (1774,887)):raise ValueError("Wrong scan dimensions")
            rgb=im.convert("RGB")
            points=rows[130*portrait+(3 if portrait in (4,5) else 0):130*(portrait+1)]
            for side in (0,1):
                strip=[(row[0],row[1+side*2],row[2+side*2]) for row in points]
                if not all(0<=row[0]<h for row in strip):raise ValueError("Invalid portrait coordinate")
                samples,keyed=sweep(rgb.load(),strip,w)
                results[f"portrait-{portrait}-side-{side}"]=dict(samples=samples,keyed=keyed)
    for job in range(3):
        row=next(r for r in body[job,0] if r[0]==205)
        with Image.open(root/"Art"/f"Scan{job}.png") as im:
            rgb=im.convert("RGB")
            edges.append(join_deltas(rgb.load(),bands[2*job],bands[2*job+1]))
            for side in (0,1):
                y,x1,x2=bands[2*job+side]
                # 衿の最初の2断面の間で補間される参照位置を検査する。
                strip=[(y,x1+.5,x2+.5),(205,row[1+2*side]+6.,row[2+2*side]-6.)]
                samples,keyed=sweep(rgb.load(),strip,1254)
                results[f"collar-{job}-side-{side}"]=dict(samples=samples,keyed=keyed)
    return dict(intervals=results,samples=sum(r["samples"] for r in results.values()),
                keyed=sum(r["keyed"] for r in results.values()),
                rimChannelDeltas=edges,maxRimChannelDelta=max(map(max,edges)),gpuVerified=False)

if __name__=="__main__":
    result=audit()
    print(json.dumps(result,indent=2))
    raise SystemExit(1 if result["keyed"] or result["maxRimChannelDelta"]>2 else 0)
