"""Resample exported MetaHuman head correctives onto our LOD2 vertex order."""
from pathlib import Path
from itertools import product
import math,struct,hashlib
root=Path(__file__).resolve().parents[1]
def layers(style):
    with (root/'Saved'/f'Expression{style}.bin').open('rb') as f:
        assert struct.unpack('<i',f.read(4))[0]==2
        for _ in range(2):
            count,targets=struct.unpack('<ii',f.read(8))
            points=list(struct.iter_unpack('<fff',f.read(count*12)))
            shapes=[]
            for j in range(targets):
                channel,n=struct.unpack('<ii',f.read(8))
                shapes.append((channel,f.read(n*16)))
            yield points,shapes
        assert not f.read(1)
def cell(p):return tuple(math.floor(x*5) for x in p)
def bake():
    (v,_),(lod,_)=layers(-1)
    index={}
    for i,p in enumerate(v):index.setdefault(cell(p),[]).append(i)
    matched={}
    for j,p in enumerate(lod):
        grid=product(*(range(x-1,x+2) for x in cell(p)))
        d,i=min((math.dist(v[i],p),i) for g in grid for i in index.get(g,[]))
        assert d<.04 and len(lod)==5999
        matched.setdefault(i,[]).append(j)
    for style in range(6):
        dna=root/'Content/Real'/f'WardCast{style}_Head.uasset'
        if not dna.exists():continue
        (mesh,shapes),(low,_)=layers(style)
        assert len(mesh)==len(v) and len(low)==len(lod) and shapes
        out=bytearray()
        for ch,raw in shapes:
            data=bytearray()
            for i,x,y,z in struct.iter_unpack('<ifff',raw):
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
