"""Measure unposed WARD body proportions from the rendered outer head, excluding hair."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re

from MeshAudit import read_head

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'Source/Ward'


def scale(profile,job):
    # WardSeam::Scale。UEのビルドに別のC++コンパイラを要求せず、試験で本体と照合する。
    height=(177.,165.,181.)[job]
    return 164./1213 if profile==5 else height/1213*(.975 if profile==3 else 1.018 if profile==4 else 1.)


def head_z(z,profile):
    # WardScalp::Shape のZ成分。首の絞り込みと表面の凹凸はX,Yのみを変更する。
    h=min(1.,max(0.,(z-158.)/7.))
    loft=.2 if profile==3 else 1.48 if profile==4 else .84
    height=.98 if profile==3 else 1.065 if profile==4 else 1.
    return (z-147.)*height+h*loft+.63


def dimensions():
    def numbers(file,marker,size):
        text=(SOURCE/file).read_text(encoding='utf8').partition(marker)[2].partition('};')[0]
        raw=re.sub(r'//[^\n]*','',text)
        values=[float(n) for n in re.findall(r'-?(?:\d+(?:\.\d*)?|\.\d+)',raw)]
        if len(values)!=size or not all(map(math.isfinite,values)):
            raise ValueError(f'Unexpected {marker} in {file}')
        return values
    widths=numbers('WardSeam.h','HalfWidths[]=',6)
    breadths=numbers('WardBodyData.h','Breadths[]=',6)
    anchors=numbers('WardApparel.h','Limb[3][2]=',30)
    return widths,breadths,[anchors[i]-anchors[i+5] for i in range(0,30,10)]


def measure(points,faces,rim):
    # 対象は顔の外皮だけ。未使用頂点、眼球、口内、首より下の面を除外。
    shell=[t for t in faces if max(t)<5999 and min(points[i][2] for i in t)>145.5]
    edges=Counter(tuple(sorted((a,b))) for t in shell for a,b in zip(t,t[1:]+t[:1]))
    if len(rim)!=50 or len(set(rim))!=50 or any(edges[tuple(sorted((rim[i-1],v)))]!=1
                                                for i,v in enumerate(rim)):
        raise ValueError('Missing or invalid 50-vertex neck seam')
    neighbors={}
    opened=set()
    for (a,b),count in edges.items():
        neighbors.setdefault(a,set()).add(b)
        neighbors.setdefault(b,set()).add(a)
        if count!=2:opened.update((a,b))
    surface=sorted(neighbors.keys()-set(rim))
    # 近似値。探索窓の端や欠けた面で顎が切れている場合は頭身を求めない。
    top=max(surface,key=lambda i:points[i][2],default=None)
    chin=min((i for i in surface if abs(points[i][0])<=1.5 and points[i][1]>=8.
              and 148.<=points[i][2]<152.5),key=lambda i:points[i][2],default=None)
    if top in opened or (top is not None and points[top][2]<165.):top=None
    if chin in opened or (chin is not None and any(points[i][2]<points[chin][2] for i in neighbors[chin])):
        chin=None

    def landmark(i,reason):
        if i is None:return dict(available=False,reason=reason)
        return dict(available=True,vertex=i,referenceCm=points[i])

    widths,breadths,shoulders=dimensions()
    rows=[]
    for profile in range(6):
        for job in range(3):
            s=scale(profile,job)
            # 靴底の基準面Z=0から頭ジョイントまで。固定した首50点はShapeを通さない。
            def world_z(i):
                return None if i is None else 1036*s+head_z(points[i][2],profile)*s/.145
            crown_z,chin_z=world_z(top),world_z(chin)
            length=None if crown_z is None or chin_z is None else crown_z-chin_z
            rows.append(dict(profile=profile,uniform=job,crownZCm=crown_z,chinProxyZCm=chin_z,
                             headLengthCm=length,heightInHeads=None if length is None else crown_z/length,
                             neckRingCenterCm=[-6*s,0.,1031*s],neckRingWidthCm=2*widths[profile]*s,
                             shoulderJointSpanCm=shoulders[job]*breadths[profile]*s))
    return dict(available=top is not None and chin is not None,geometryModified=False,visualReviewRequired=True,
                space='Neutral body in cm, soles at Z=0. No hair, expression, pose or actor transform.',
                method='Highest skin vertex and lowest local skin vertex with |X|<=1.5, Y>=8, 148<=Z<152.5 in Head.bin. Chin is a geometric proxy. Neck and shoulders use assembly dimensions.',
                crown=landmark(top,'No closed crown at or above reference Z=165 cm'),
                chinProxy=landmark(chin,'No closed local minimum below the lips in the central probe'),
                rows=rows)


def inspect_head(path):
    if not path.is_file():
        return dict(available=False,reason=f'Missing {path.name}',rows=[])
    src=(SOURCE/'WardMode.cpp').read_text(encoding='utf8')
    rim=list(map(int,re.findall(r'\d+',src.split('int Rim[] = {')[1].split('}')[0])))
    return measure(*read_head(path),rim)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('head',type=Path,nargs='?',default=ROOT/'Content/WardData/Head.bin')
    print(json.dumps(inspect_head(parser.parse_args().head),indent=2,allow_nan=False))
