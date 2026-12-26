"""Generate a deterministic, original RGBA wall-wear mask using only the Python stdlib."""
import math
import random
import struct
import zlib
from pathlib import Path

def png_chunk(kind,data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)

def generate(size=128, seed=9041):
    if not 16<=size<=1024:raise ValueError("size out of range")
    rng=random.Random(seed)
    spots=[(rng.random(),rng.random(),rng.uniform(.04,.17),rng.uniform(5,22)) for _ in range(12)]
    scratches=[(rng.random(),rng.random(),rng.uniform(.03,.13)) for _ in range(14)]
    image=bytearray()
    for y in range(size):
        image.append(0)
        v=y/(size-1)
        for x in range(size):
            u=x/(size-1)
            # Soft edge wear and sparse surface scuffs, alpha capped to preserve original wall paint.
            tone=sum(a*math.exp(-((u-cx)**2+(v-cy)**2)/(2*r*r)) for cx,cy,r,a in spots)
            edge=min(u,1-u,v,1-v)
            tone+=7*math.exp(-edge*19)
            for sx,sy,length in scratches:
                if sx<=u<=sx+length and abs(v-sy-.17*(u-sx))<.003:
                    tone+=12
            tone+=rng.random()*3
            image.extend((111,105,94,min(43,int(tone))))
    header=struct.pack(">IIBBBBB",size,size,8,6,0,0,0)
    return b"\x89PNG\r\n\x1a\n"+png_chunk(b"IHDR",header)+png_chunk(b"IDAT",zlib.compress(image,9))+png_chunk(b"IEND",b"")

def write(path,size=128,seed=9041):
    path=Path(path)
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(generate(size,seed))
    return path

if __name__=="__main__":
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    print(write(args.output))
