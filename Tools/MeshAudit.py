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

def skin_triangles(pts,faces):
    # FHeadSource は最初の頂点で部位を判定し、全頂点が切断面より上の三角形を使う。
    return [t for t in faces if t[0]<5999 and min(pts[i][2] for i in t)>145.5]


def edge(a,b):
    return (a,b) if a<b else (b,a)


def collapsed_face(pts,triangle):
    a,b,c=triangle
    x=[pts[b][i]-pts[a][i] for i in range(3)]
    y=[pts[c][i]-pts[a][i] for i in range(3)]
    normal=(x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0])
    return sum(v*v for v in normal)<1e-16


def neck_topology(pts,head,rim):
    if not head:raise ValueError("No head triangles match Ward filter")
    if len(set(rim))!=len(rim) or len(rim)<3 or any(x<0 or x>=len(pts) for x in rim):
        raise ValueError("Invalid seam rim")
    edges=Counter(edge(t[k],t[(k+1)%3]) for t in head for k in range(3))
    # WardSeam::Boundary と同じく、閉じた輪郭の隣接辺を方向によらず各1回だけ要求する。
    expected={edge(rim[k-1],v) for k,v in enumerate(rim)}
    bad=[(*e,edges[e]) for e in sorted(expected) if edges[e]!=1]
    rim_set=set(rim)
    broken=[(*e,n) for e,n in edges.items() if e not in expected and n!=2 and rim_set.intersection(e)]
    other=[e for e,n in edges.items() if n==1 and e not in expected and not rim_set.intersection(e)]
    # 頂点だけが接した別の面群は辺の使用数だけでは検出できない。
    links={v:{} for v in rim}
    collapsed=0
    for t in head:
        if not rim_set.intersection(t):continue
        collapsed+=collapsed_face(pts,t)
        for k,v in enumerate(t):
            if v not in links:continue
            a,b=t[k-1],t[(k+1)%3]
            links[v].setdefault(a,set()).add(b)
            links[v].setdefault(b,set()).add(a)
    disconnected=[]
    for k,v in enumerate(rim):
        visited=set()
        todo=[rim[k-1]]
        while todo:
            n=todo.pop()
            if n in visited:continue
            visited.add(n)
            todo.extend(links[v].get(n,()))
        if visited!=links[v].keys():disconnected.append(v)
    warnings=[]
    if other:warnings.append(f'Open skin edges outside neck rim: {len(other)}')
    # 元データのXYと固定スロットの向きを記録。実物で未確定な投影の角度に閾値は設けない。
    alignment=None
    if len(rim)==50:
        angles=[math.pi*((k+12)/25.-.5) for k in range(50)]
        alignment=[sum(pts[v][axis]*fn(a) for v,a in zip(rim,angles))/25.
                   for axis,fn in enumerate((math.sin,math.cos))]
        if min(alignment)<=0.:warnings.append('Review neck slot orientation against reference XY')
    return edges,dict(seamMatches=not (bad or broken or collapsed or disconnected),
                      seamEdges=len(expected)-len(bad),boundaryComplete=not bad,
                      invalidRimEdgeUses=bad,brokenEdgesAtRim=broken,collapsedFacesAtRim=collapsed,
                      disconnectedRimVertices=disconnected,otherOpenSkinEdges=len(other),
                      referenceSlotAlignmentCm=alignment,warnings=warnings)


def audit(pts,faces,rim):
    # 首の輪郭用の外皮、実描画の顔全体、眼球を区別する。
    rendered=[t for t in faces if t[0]<8243 and min(pts[i][2] for i in t)>145.5]
    head=skin_triangles(pts,rendered)
    edges,seam=neck_topology(pts,head,rim)
    rim_set=set(rim)
    protected=set(rim_set)
    # Freeze the one-ring adjacent to the seam in any future decimation plan.
    for t in head:
        if rim_set.intersection(t):protected.update(t)
    near=sum(bool(protected.intersection(t)) for t in head)
    zero=sum(collapsed_face(pts,t) for t in head)
    return dict(vertices=len(pts),allTriangles=len(faces),headTriangles=len(head),
                renderedFaceTriangles=sum(t[0]<7799 for t in rendered),
                renderedEyeTriangles=sum(7799<=t[0]<8243 for t in rendered),
                renderedTotalTriangles=len(rendered),
                usedHeadVertices=len({i for t in head for i in t}),
                **seam,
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
