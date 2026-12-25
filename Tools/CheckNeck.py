import collections,math,struct,re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
data=(root/'Content/WardData/Head.bin').read_bytes()
n,m=struct.unpack_from('<ii',data)
xyz=list(struct.iter_unpack('<fff',data[8:8+12*n]))
faces=list(struct.iter_unpack('<iii',data[8+12*n:]))
edges=collections.Counter(tuple(sorted((t[k],t[(k+1)%3]))) for t in faces if t[0]<5999 and min(xyz[i][2] for i in t)>145.5 for k in range(3))
border={e for e,c in edges.items() if c==1 and max(xyz[i][2] for i in e)<151}
src=(root/'Source/Ward/WardMode.cpp').read_text(encoding='utf8')
rim=list(map(int,re.findall(r'\d+',src.split('int Rim[] = {')[1].split('}')[0])))
assert len(rim)==50 and border=={tuple(sorted((rim[k-1],rim[k])))for k in range(len(rim))}
worst=0
for profile,scale in enumerate([177,165,181,177*.975,177*1.018,164]):
    scale/=1213
    for k in range(50):
        i=(k+12)%50
        a=math.pi*(i/25-.5)
        b=math.pi*(i%25/25-.5+i//25)
        width=32 if profile==3 else 28
        body=[(30*math.cos(b)-6)*scale,width*math.sin(b)*scale,1031*scale]
        neck=[(30*math.cos(a)-6)*scale,width*math.sin(a)*scale,-5*scale+1036*scale]
        worst=max(worst,math.dist(body,neck))
assert worst<1e-8
print('50 connected edges x 6 profiles, rest-pose max gap (cm)',worst)
