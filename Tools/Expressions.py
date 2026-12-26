"""Resample exported MetaHuman head correctives onto our LOD2 vertex order."""
import argparse
import hashlib
from itertools import product
import math
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory

root=Path(__file__).resolve().parents[1]
LOD_VERTICES=5999
MAGIC=0x57415244


def read_exact(stream,n):
    raw=stream.read(n)
    if len(raw)!=n:
        raise ValueError(f'{stream.name}: truncated at byte {stream.tell()}')
    return raw


def read_shape(stream,vertices,*,baked=False):
    channel,n=struct.unpack('<ii',read_exact(stream,8))
    if not 0<=channel<=65535 or not 0<=n<=vertices:
        raise ValueError(f'{stream.name}: invalid channel {channel} or offset count {n}')
    raw=read_exact(stream,n*16)
    # LOD2へ転送されない頂点も検証。途中で切れた16バイト単位のデータも許さない。
    for i,x,y,z in struct.iter_unpack('<ifff',raw):
        if not 0<=i<vertices or not all(map(math.isfinite,(x,y,z))):
            raise ValueError(f'{stream.name}: invalid offset for channel {channel}, vertex {i}')
        if baked and x==y==z==0.:
            raise ValueError(f'{stream.name}: unexpected zero offset at vertex {i}')
    return channel,raw


def layers(style):
    with (root/'Saved'/f'Expression{style}.bin').open('rb') as f:
        if struct.unpack('<i',read_exact(f,4))[0]!=2:
            raise ValueError(f'{f.name}: expected two layers')
        for lod in (0,2):
            count,targets=struct.unpack('<ii',read_exact(f,8))
            if not 1<=count<=100000 or not 0<=targets<=4096 or (lod==2 and count!=LOD_VERTICES):
                raise ValueError(f'{f.name}: invalid LOD{lod} counts {count}, {targets}')
            points=list(struct.iter_unpack('<fff',read_exact(f,count*12)))
            if any(not all(map(math.isfinite,p)) for p in points):
                raise ValueError(f'{f.name}: nonfinite LOD{lod} position')
            yield points,[read_shape(f,count) for _ in range(targets)]
        if f.read(1):
            raise ValueError(f'{f.name}: trailing bytes')


def cast():
    for style in range(6):
        dna=root/'Content/Real'/f'WardCast{style}_Head.uasset'
        if dna.is_file():
            yield style,dna,root/'Content/WardData'/f'Corrections{style}.bin'


def check():
    # 生成元のDNAより古い補正は、同じ人物番号でも再作成する。
    for style,dna,dest in cast():
        if dest.stat().st_mtime_ns<dna.stat().st_mtime_ns:
            raise ValueError(f'{dest.name} is older than {dna.name}')
        with dest.open('rb') as f:
            tag,identity,count=struct.unpack('<iii',read_exact(f,12))
            if tag!=MAGIC or identity!=style or not 1<=count<=4096:
                raise ValueError(f'{dest.name}: invalid corrections header')
            active=False
            for _ in range(count):
                _,raw=read_shape(f,LOD_VERTICES,baked=True)
                if raw:active=True
            if not active or f.read(1):
                raise ValueError(f'{dest.name}: empty corrections or trailing bytes')


def cell(p):return tuple(math.floor(x*5) for x in p)


def bake():
    (v,_),(lod,_)=layers(-1)
    index={}
    for i,p in enumerate(v):index.setdefault(cell(p),[]).append(i)
    matched={}
    for j,p in enumerate(lod):
        grid=product(*(range(x-1,x+2) for x in cell(p)))
        d,i=min(((math.dist(v[i],p),i) for g in grid for i in index.get(g,[])),default=(math.inf,-1))
        if d>=.04:
            raise ValueError(f'Expression-1.bin: no reference match for LOD2 vertex {j}')
        matched.setdefault(i,[]).append(j)

    # 全員分を同一ファイルシステムへ仮出力。不正な人物がいても既存の補正を残す。
    pending=[]
    with TemporaryDirectory(dir=root/'Content/WardData') as staging:
        for style,_,dest in cast():
            (mesh,shapes),(low,_)=layers(style)
            if len(mesh)!=len(v) or len(low)!=len(lod) or not shapes:
                raise ValueError(f'Expression{style}.bin: mismatched vertices or missing targets')
            out=bytearray()
            for ch,raw in shapes:
                data=bytearray()
                for i,x,y,z in struct.iter_unpack('<ifff',raw):
                    if i in matched and x*x+y*y+z*z>1e-9:
                        for j in matched[i]:
                            data.extend(struct.pack('<ifff',j,x,z,-y))
                if len(data)>16*LOD_VERTICES:
                    raise ValueError(f'Expression{style}.bin: too many offsets for channel {ch}')
                out.extend(struct.pack('<ii',ch,len(data)//16))
                out.extend(data)
            if len(out)==8*len(shapes):
                raise ValueError(f'Expression{style}.bin: no active LOD2 corrections')
            temp=Path(staging)/dest.name
            temp.write_bytes(struct.pack('<iii',MAGIC,style,len(shapes))+out)
            pending.append((temp,dest,(style,len(shapes),len(out),hashlib.sha256(out).hexdigest()[:12])))
        for temp,dest,summary in pending:
            temp.replace(dest)
            print(*summary,flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true',help='Validate existing corrections without baking')
    try:
        check() if parser.parse_args().check else bake()
    except (OSError,ValueError) as error:
        print(error,file=sys.stderr)
        sys.exit(1)
