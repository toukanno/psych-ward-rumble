import collections,math,re,json
from MeshAudit import audit
from NeckMeshValidation import read_head
from pathlib import Path
root=Path(__file__).resolve().parents[1]
data=(root/'Content/WardData/Head.bin').read_bytes()
xyz,faces=read_head(data)
edges=collections.Counter(tuple(sorted((t[k],t[(k+1)%3]))) for t in faces if t[0]<5999 and min(xyz[i][2] for i in t)>145.5 for k in range(3))
border={e for e,c in edges.items() if c==1 and max(xyz[i][2] for i in e)<151}
src=(root/'Source/Ward/WardMode.cpp').read_text(encoding='utf8')
rim=list(map(int,re.findall(r'\d+',src.split('int Rim[] = {')[1].split('}')[0])))
if len(rim)!=50 or len(set(rim))!=50 or border!={tuple(sorted((rim[k-1],rim[k])))for k in range(len(rim))}:
    raise RuntimeError('Head.bin: unexpected neck rim topology; regenerate compatible mesh before packaging')
report=audit(xyz,faces,rim)
audit_path=root/'Saved/Release/MeshAudit.json'
audit_path.parent.mkdir(parents=True,exist_ok=True)
audit_path.write_text(json.dumps(report,indent=2),encoding='utf8')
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
if worst>=1e-8: raise RuntimeError(f'Neck rest-pose gap: {worst} cm')
print('50 connected edges x 6 profiles, rest-pose max gap (cm)',worst)

# Sweep the exact rim compensation used in AnimateFace, including inverse normals.
import csv
log=root/'Saved'/'Release'/'Neck.csv'
log.parent.mkdir(parents=True,exist_ok=True)
if not all(token in src for token in ('Undo.RotateVector(F.Neutral[N])','Undo.RotateVector(F.Normal[N])')):
    raise RuntimeError('Neck compensation source contract changed; update geometry test')
def rotate(p,yaw,pitch,roll,inverse=False):
    v=list(p)
    seq=[(1,2,roll),(2,0,pitch),(0,1,yaw)]
    for x,y,a in (reversed(seq) if inverse else seq):
        r=math.radians(-a if inverse else a)
        c,s=math.cos(r),math.sin(r)
        v[x],v[y]=c*v[x]-s*v[y],s*v[x]+c*v[y]
    return v
with log.open('w',newline='') as stream:
    writer=csv.writer(stream)
    writer.writerow(['Profile','Motion','MaxGapCm','Frame','Yaw','Pitch','Roll','Vertex'])
    for p,h in enumerate([177,165,181,177*.975,177*1.018,164]):
        for motion,axes in [('turn',(60,0,0)),('lookUp',(0,28,0)),('nod',(0,-34,0)),('run',(8,6,5)),('throw',(42,18,15)),('cart',(17,-25,9)),('hurt',(10,34,25))]:
            best=(-1,)
            for f in range(61):
                angles=[a*(math.sin(math.pi*f/60) if motion in ('lookUp','nod') else math.cos(math.pi*f/60)) for a in axes]
                for i in range(50):
                    a=math.pi*(i/25-.5)
                    p0=[x*h/1213 for x in [30*math.cos(a)-6,(32 if p==3 else 28)*math.sin(a),-5]]
                    gap=math.dist(p0,rotate(rotate(p0,*angles,inverse=True),*angles))
                    best=max(best,(gap,f,*angles,i))
            if best[0]>=1e-6: raise RuntimeError(f'Neck compensation gap: {best}')
            writer.writerow([p,motion,*best])
print('Neck compensation simulation:',log)
