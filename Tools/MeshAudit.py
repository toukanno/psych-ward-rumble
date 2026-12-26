"""Read and audit generated Head.bin without altering topology or rig indexes."""
from collections import Counter
import argparse
import json
import math
from pathlib import Path
import struct

def read_head(path):
    data=Path(path).read_bytes()
    if len(data)<8:raise ValueError("Missing header")
    n,m=struct.unpack_from("<ii",data)
    if not 1<=n<=100000 or not 1<=m<=300000 or len(data)!=8+12*(n+m):
        raise ValueError("Invalid Head.bin size or counts")
    pts=list(struct.iter_unpack("<fff",data[8:8+12*n]))
    faces=list(struct.iter_unpack("<iii",data[8+12*n:]))
    if any(not math.isfinite(v) for p in pts for v in p):raise ValueError("Nonfinite coordinate")
    if any(i<0 or i>=n for t in faces for i in t):raise ValueError("Out-of-range vertex index")
    return pts,faces

def audit(pts,faces,rim):
    # 首の輪郭用の外皮、実描画の顔全体、眼球を区別する。
    rendered=[t for t in faces if t[0]<8243 and min(pts[i][2] for i in t)>145.5]
    head=[t for t in rendered if t[0]<5999]
    if not head:raise ValueError("No head triangles match Ward filter")
    if len(set(rim))!=len(rim) or len(rim)<3 or any(x<0 or x>=len(pts) for x in rim):
        raise ValueError("Invalid seam rim")
    edges=Counter(tuple(sorted((t[k],t[(k+1)%3]))) for t in head for k in range(3))
    boundary={e for e,c in edges.items() if c==1 and max(pts[i][2] for i in e)<151}
    expected={tuple(sorted((rim[k-1],rim[k]))) for k in range(len(rim))}
    rim_set=set(rim)
    protected=set(rim_set)
    # Freeze the one-ring adjacent to the seam in any future decimation plan.
    for t in head:
        if rim_set.intersection(t):protected.update(t)
    near=sum(bool(protected.intersection(t)) for t in head)
    zero=0
    for a,b,c in head:
        x=[pts[b][i]-pts[a][i] for i in range(3)]
        y=[pts[c][i]-pts[a][i] for i in range(3)]
        normal=(x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0])
        zero+=sum(v*v for v in normal)<1e-16
    return dict(vertices=len(pts),allTriangles=len(faces),headTriangles=len(head),
                renderedFaceTriangles=sum(t[0]<7799 for t in rendered),
                renderedEyeTriangles=sum(7799<=t[0]<8243 for t in rendered),
                renderedTotalTriangles=len(rendered),
                usedHeadVertices=len({i for t in head for i in t}),
                seamMatches=boundary==expected,seamEdges=len(boundary),
                protectedVertices=len(protected),protectedTriangles=near,
                unprotectedTriangles=len(head)-near,nonManifoldEdges=sum(c>2 for c in edges.values()),
                zeroAreaTriangles=zero,geometryModified=False)

if __name__=="__main__":
    import re
    root=Path(__file__).resolve().parents[1]
    p=argparse.ArgumentParser()
    p.add_argument("head",type=Path,nargs="?",default=root/"Content/WardData/Head.bin")
    p.add_argument("--output",type=Path,default=root/"Saved/Release/MeshAudit.json")
    args=p.parse_args()
    src=(root/"Source/Ward/WardMode.cpp").read_text(encoding="utf8")
    rim=list(map(int,re.findall(r"\d+",src.split("int Rim[] = {")[1].split("}")[0])))
    pts,faces=read_head(args.head)
    report=audit(pts,faces,rim)
    if len(rim)!=50 or not report["seamMatches"]:raise RuntimeError("Head.bin seam differs from expected 50-ring")
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(report,indent=2),encoding="utf8")
    print(json.dumps(report,indent=2))
