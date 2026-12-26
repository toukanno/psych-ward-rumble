"""Resample exported MetaHuman head correctives onto our LOD2 vertex order."""
from pathlib import Path
from itertools import product
import math,struct,hashlib
root=Path(__file__).resolve().parents[1]
def layers(style):
    with (root/'Saved'/f'Expression{style}.bin').open('rb') as f:
        # -O でもヘッダー読み取りを省略しない。途中で切れた出力は使用しない。
        def read_exact(size):
            data = f.read(size)
            if len(data) != size:
                raise ValueError(f'Truncated expression data: {f.name}')
            return data
        if struct.unpack('<i',read_exact(4))[0]!=2:
            raise ValueError(f'Unexpected expression layer count: {f.name}')
        for _ in range(2):
            count,targets=struct.unpack('<ii',read_exact(8))
            if count <= 0 or not 0 <= targets <= 4096:
                raise ValueError(f'Invalid expression counts: {f.name}')
            points=list(struct.iter_unpack('<fff',read_exact(count*12)))
            shapes=[]
            for j in range(targets):
                channel,n=struct.unpack('<ii',read_exact(8))
                if channel < 0 or not 0 <= n <= count:
                    raise ValueError(f'Invalid shape header: {f.name}')
                shapes.append((channel,read_exact(n*16)))
            yield points,shapes
        if f.read(1):
            raise ValueError(f'Trailing expression data: {f.name}')
def cell(p):return tuple(math.floor(x*5) for x in p)
def bake():
    (v,_),(lod,_)=layers(-1)
    if len(lod)!=5999:
        raise ValueError('Expected 5999 LOD2 vertices in Expression-1.bin')
    index={}
    for i,p in enumerate(v):index.setdefault(cell(p),[]).append(i)
    matched={}
    for j,p in enumerate(lod):
        grid=product(*(range(x-1,x+2) for x in cell(p)))
        d,i=min((math.dist(v[i],p),i) for g in grid for i in index.get(g,[]))
        if d>=.04:
            raise ValueError(f'Unmatched LOD2 vertex {j} in Expression-1.bin')
        matched.setdefault(i,[]).append(j)
    for style in range(6):
        dna=root/'Content/Real'/f'WardCast{style}_Head.uasset'
        if not dna.exists():continue
        (mesh,shapes),(low,_)=layers(style)
        if len(mesh)!=len(v) or len(low)!=len(lod) or not shapes:
            raise ValueError(f'Incompatible expression mesh for {dna.name}')
        out=bytearray()
        for ch,raw in shapes:
            data=bytearray()
            for i,x,y,z in struct.iter_unpack('<ifff',raw):
                if not 0<=i<len(mesh) or not all(map(math.isfinite,(x,y,z))):
                    raise ValueError(f'Invalid expression delta for {dna.name}, channel {ch}')
                if i in matched and x*x+y*y+z*z>1e-9:
                    for j in matched[i]:
                        data.extend(struct.pack('<ifff',j,x,z,-y))
            out.extend(struct.pack('<ii',ch,len(data)//16))
            out.extend(data)
        dest=root/'Content/WardData'/f'Corrections{style}.bin'
        temp=dest.with_suffix('.tmp')
        temp.write_bytes(struct.pack('<iii',0x57415244,style,len(shapes))+out)
        temp.replace(dest)
        print(style,len(shapes),len(out),hashlib.sha256(out).hexdigest()[:12],flush=True)
if __name__=='__main__':bake()
