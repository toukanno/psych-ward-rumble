"""Head.py のバインド姿勢を読み取り専用で検査。座標は人物別 FitRest 変形前の cm。"""
import math
from pathlib import Path
import re
import struct


def _product(a,b):
    x,y,z,w=a
    i,j,k,r=b
    return (w*i+x*r+y*k-z*j,w*j-x*k+y*r+z*i,
            w*k+x*j-y*i+z*r,w*r-x*i-y*j-z*k)


def _rotate(q,v):
    return _product(_product(q,(*v,0.)),(-q[0],-q[1],-q[2],q[3]))[:3]


def audit_bind(path, xyz, rim):
    """WardRig.inl と同じ制限で読み、頭部・首の関節と50点の影響をJSON用に返す。"""
    rim=list(rim)
    if len(rim)!=50 or len(set(rim))!=50 or any(not 0<=i<len(xyz) for i in rim):
        raise ValueError('Expected 50 distinct valid neck vertices')
    if any(len(xyz[i])!=3 or not all(map(math.isfinite,xyz[i])) for i in rim):
        raise ValueError('Invalid neck coordinates')
    center=[math.fsum(xyz[i][axis] for i in rim)/len(rim) for axis in range(3)]
    warnings=[]
    bones=[]
    rotations=[]
    names=set()
    root_count=0
    totals={}
    ring_weights={}
    unweighted=0
    nonunit=0
    duplicate=0
    nonunit_quats=0
    peak_quat_error=0.
    peak_weight_error=0.
    max_links=0
    regions={'head':[],'neck':[]}
    ring_set=set(rim)
    with Path(path).open('rb') as stream:
        def read_exact(n):
            data=stream.read(n)
            if len(data)!=n:
                raise ValueError(f'Truncated Bind.bin at byte {stream.tell()}')
            return data

        def unpack(fmt):
            return struct.unpack(fmt,read_exact(struct.calcsize(fmt)))

        count,vertices=unpack('<ii')
        if not 1<=count<=4096 or not 1<=vertices<=100000:
            raise ValueError('Invalid Bind.bin header')
        if vertices!=len(xyz):
            raise ValueError('Head.bin and Bind.bin vertex counts differ')
        for index in range(count):
            parent,length=unpack('<ii')
            if not -1<=parent<index or not 1<=length<=255:
                raise ValueError(f'Invalid bone hierarchy or name length at {index}')
            raw=read_exact(length)
            name=raw.split(b'\x00',1)[0].decode('ascii',errors='replace')
            if not name or not raw.endswith(b'\x00') or b'\x00' in raw[:-1] or '\ufffd' in name:
                warnings.append(f'Check bone name at index {index}')
            if name.casefold() in names:
                warnings.append(f'Duplicate bone name at index {index}')
            names.add(name.casefold())
            transform=unpack('<7f')
            if not all(map(math.isfinite,transform)):
                raise ValueError(f'Nonfinite bone transform at {index}')
            position=transform[:3]
            q=transform[3:]
            norm=math.hypot(*q)
            if norm<=1.e-4:
                raise ValueError(f'Degenerate bone quaternion at {index}')
            peak_quat_error=max(peak_quat_error,abs(norm-1.))
            nonunit_quats+=abs(norm-1.)>1.e-4
            q=tuple(t/norm for t in q)
            if parent<0:
                root_count+=1
                world=position
            else:
                # 親の回転で子の並進を変換する。UE での Local * Parent と同じ順序。
                offset=_rotate(rotations[parent],position)
                world=tuple(a+b for a,b in zip(bones[parent]['referenceCm'],offset))
                q=_product(rotations[parent],q)
                scale=math.hypot(*q)
                q=tuple(t/scale for t in q)
            rotations.append(q)
            bones.append(dict(index=index,parent=parent,name=name,localCm=position,
                              referenceCm=world,distanceFromRimCenterCm=math.dist(world,center)))
            for key,candidates in regions.items():
                if re.search(r'(?:^|[^a-z])'+key+r'(?=$|[^a-z])',name.casefold()):
                    candidates.append(bones[-1])
        for vertex in range(vertices):
            links,=unpack('<i')
            if not 0<=links<=64:
                raise ValueError(f'Invalid number of influences at vertex {vertex}')
            max_links=max(max_links,links)
            weights={}
            for bone,weight in struct.iter_unpack('<if',read_exact(8*links)):
                if not 0<=bone<count:
                    raise ValueError(f'Invalid bone index at vertex {vertex}')
                if not math.isfinite(weight) or not -1.e-6<=weight<=1.000001:
                    raise ValueError(f'Invalid skin weight at vertex {vertex}')
                weights[bone]=weights.get(bone,0.)+weight
            duplicate+=len(weights)<links
            total=math.fsum(weights.values())
            if total<=1.e-8:
                unweighted+=1
            else:
                peak_weight_error=max(peak_weight_error,abs(total-1.))
                nonunit+=abs(total-1.)>1.e-3
            if vertex in ring_set:
                values={k:v for k,v in weights.items() if v>0.}
                ring_weights[vertex]=dict(vertex=vertex,weightSum=total,
                                          influences=[dict(bone=k,weight=v) for k,v in sorted(values.items())])
                for bone,w in values.items():
                    entry=totals.setdefault(bone,dict(**bones[bone],vertices=0,sumWeight=0.))
                    entry['vertices']+=1
                    entry['sumWeight']+=w
        if stream.read(1):raise ValueError('Trailing bytes in Bind.bin')
    for label,candidates in regions.items():
        if not candidates:warnings.append(f'No {label} bone recognized by name')
    if root_count!=1:warnings.append(f'Multiple skeleton roots: {root_count}')
    if unweighted:warnings.append(f'Vertices with no positive total weight: {unweighted}')
    if nonunit:warnings.append(f'Vertices with nonunit weight sum: {nonunit}')
    if duplicate:warnings.append(f'Vertices with repeated bone influences: {duplicate}')
    if nonunit_quats:warnings.append(f'Normalized reference quaternions: {nonunit_quats}')
    weighted=sum(bool(ring_weights[i]['influences']) for i in rim)
    if weighted!=50:warnings.append(f'Neck vertices with no positive weights: {50-weighted}')
    return dict(space='Head.bin reference space before FitRest, cm',bones=count,vertices=vertices,
                rootCount=root_count,rotationMaxNormError=peak_quat_error,
                unweightedVertices=unweighted,nonUnitWeightVertices=nonunit,
                weightedVertexMaxSumError=peak_weight_error,maxInfluences=max_links,
                namedCandidates=regions,rimCenterCm=center,weightedRimVertices=weighted,
                rimInfluenceBones=sorted(totals.values(),key=lambda b:(-b['sumWeight'],b['index'])),
                rimVertices=[ring_weights[i] for i in rim],warnings=warnings)
