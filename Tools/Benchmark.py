"""Compare the same fixed-step 6-player sequence with and without strand rendering."""
import argparse,csv,subprocess,statistics,tempfile,math
from pathlib import Path
root=Path(__file__).resolve().parents[1]
from EnginePath import project_version
version=project_version()
output=root/'Dist' if version=='5.8' else root/'Dist'/f'UE_{version}'
output.mkdir(parents=True,exist_ok=True)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("exe",nargs="?",type=Path)
parser.add_argument("--output",type=Path)
args=parser.parse_args()
exe=args.exe.resolve() if args.exe else output/'Windows/Ward.exe'
if not exe.is_file():raise FileNotFoundError(exe)
logs=root/'Saved/Release'
logs.mkdir(parents=True,exist_ok=True)
folder=Path(tempfile.mkdtemp(prefix='Frames-',dir=logs))
summary=[]
for i in range(3):
    for hair in ([1,0] if i%2==0 else [0,1]):
        user=folder/f'run{i}-{hair}'
        cmd=[exe,'-WardBench','-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended','-NoSound',f'-UserDir={user}']
        if not hair:cmd.append('-WardNoHair')
        subprocess.run(cmd,check=True,timeout=240)
        with (user/'Saved/Bench.csv').open(encoding='utf-8-sig') as f:rows=list(csv.DictReader(f))
        if len(rows)!=240 or not all((r['Width'],r['Height'])==('1920','1080') for r in rows):raise RuntimeError('Invalid benchmark dimensions or frame count')
        times=sorted(float(r['FrameMs']) for r in rows)
        if not all(math.isfinite(t) and t>0 for t in times):raise RuntimeError('Invalid frame duration')
        gpu=[float(r['GpuMs']) for r in rows if math.isfinite(float(r['GpuMs'])) and float(r['GpuMs'])>0]
        median=statistics.median(gpu) if gpu else None
        item=[i+1,hair,len(rows),round(statistics.median(times),3),median,round(1000/statistics.mean(times),2),round(1000/statistics.mean(times[-3:]),2)]
        summary.append(item)
        print(item,flush=True)
destination=args.output or output/'Groom1080.csv'
destination.parent.mkdir(parents=True,exist_ok=True)
with destination.open('w',newline='',encoding='utf-8-sig') as f:
    w=csv.writer(f);w.writerow(['Run','Hair','Frames','MedianFrameMs','MedianGPUMs','MeanFPS','Low1PctFPS']);w.writerows(summary)
