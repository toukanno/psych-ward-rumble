"""首輪郭の位置と回転補償の数値試験。通常ビルドでは実Head.binの検査も必須。"""
import argparse
import collections
import csv
import json
import math
from pathlib import Path
import re
import BodyProportions
from MeshAudit import read_head, audit
from BindAudit import audit_bind
from FaceLandmarks import measure

ROOT=Path(__file__).resolve().parents[1]
MOTIONS={'turn':(60,0,0),'lookUp':(0,28,0),'nod':(0,-34,0),'run':(8,6,5),
         'throw':(42,18,15),'cart':(17,-25,9),'hurt':(10,34,25)}


def verify_topology(src):
    xyz,faces=read_head(ROOT/'Content/WardData/Head.bin')
    edges=collections.Counter(tuple(sorted((t[k],t[(k+1)%3]))) for t in faces
                              if t[0]<5999 and min(xyz[i][2] for i in t)>145.5 for k in range(3))
    border={e for e,c in edges.items() if c==1 and max(xyz[i][2] for i in e)<151}
    rim=list(map(int,re.findall(r'\d+',src.split('int Rim[] = {')[1].split('}')[0])))
    report=audit(xyz,faces,rim)
    if len(rim)!=50 or not report["seamMatches"] or border!={tuple(sorted((rim[k-1],rim[k])))for k in range(len(rim))}:
        raise RuntimeError("Head.bin neck-ring topology changed")
    report['faceLandmarks']=measure(xyz,faces)
    report['bodyProportions']=BodyProportions.measure(xyz,faces,rim)
    report['bind']=audit_bind(ROOT/'Content/WardData/Bind.bin',xyz,rim)
    path=ROOT/'Saved/Release/MeshAudit.json'
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(report,indent=2),encoding='utf8')


def rotate(p,yaw,pitch,roll,inverse=False):
    v=list(p)
    seq=[(1,2,roll),(2,0,pitch),(0,1,yaw)]
    for x,y,a in (reversed(seq) if inverse else seq):
        r=math.radians(-a if inverse else a)
        c,s=math.cos(r),math.sin(r)
        v[x],v[y]=c*v[x]-s*v[y],s*v[x]+c*v[y]
    return v


def sweep(path):
    header=(ROOT/"Source/Ward/WardSeam.h").read_text(encoding="utf8")
    widths=list(map(float,header.split("constexpr double HalfWidths[]={")[1].split("}")[0].split(",")))
    if len(widths)!=6 or not all(28.<=w<=40. for w in widths):
        raise RuntimeError("Unexpected neck half-widths")
    worst=0.
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open('w',newline='') as stream:
        writer=csv.writer(stream)
        writer.writerow(['Profile','Uniform','Motion','MaxGapCm','Frame','Yaw','Pitch','Roll','Vertex'])
        for profile in range(6):
            width=widths[profile]
            for job in range(3):
                scale=BodyProportions.scale(profile,job)
                pairs=[]
                for slot in range(50):
                    a=math.pi*(slot/25-.5)
                    b=math.pi*(slot%25/25-.5+slot//25)
                    head=[v*.145*(scale/.145) for v in (30*math.cos(a)-6,width*math.sin(a),-5)]
                    body=[(30*math.cos(b)-6)*scale,width*math.sin(b)*scale,1031*scale]
                    pairs.append((head,body))
                for motion,axes in MOTIONS.items():
                    best=(-1,)
                    for frame in range(61):
                        phase=math.pi*frame/60
                        weight=math.sin(phase) if motion in ('lookUp','nod') else math.cos(phase)
                        angles=[axis*weight for axis in axes]
                        for slot,(head,body) in enumerate(pairs):
                            # 頭のローカル位置を逆回転し、親ジョイントの変換後に胴側と比較。
                            world=rotate(rotate(head,*angles,inverse=True),*angles)
                            world[2]+=1036*scale
                            gap=math.dist(body,world)
                            if not math.isfinite(gap):raise RuntimeError("Invalid neck geometry")
                            best=max(best,(gap,frame,*angles,slot))
                    if best[0]>=1e-6:raise RuntimeError(f"Neck compensation failed: {motion} {best}")
                    writer.writerow([profile,job,motion,*best])
                    worst=max(worst,best[0])
    return worst


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--analytic',action='store_true',help='数値試験のみ。実メッシュ検証の代用には使えない')
    args=parser.parse_args()
    src=(ROOT/'Source/Ward/WardMode.cpp').read_text(encoding='utf8')
    for key in ('Undo.RotateVector(F.Neutral[N])','Undo.RotateVector(F.Normal[N])',
                'WardSeam::Scale(Job,F.Portrait)','WardSeam::Width(Portrait)','WardSeam::Width(ID)'):
        if key not in src:raise RuntimeError(f"Missing compensation or seam dimensions: {key}")
    if not args.analytic:
        verify_topology(src)
    path=ROOT/('Saved/GraphicsOffline/NeckAnalytic.csv' if args.analytic else 'Saved/Release/Neck.csv')
    print('Analytic max gap (cm):',sweep(path),'Head.bin checked:',not args.analytic,'CSV:',path)


if __name__=='__main__':
    main()
