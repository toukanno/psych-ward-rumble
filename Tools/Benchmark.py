"""Compare the same fixed-step 6-player sequence at requested resolutions."""
import argparse
import csv
import math
import subprocess
import statistics
import tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def resolution(value):
    try:
        w,h=(int(x) for x in value.lower().split('x'))
        if not (320<=w<=7680 and 180<=h<=4320):raise ValueError
        return w,h
    except ValueError:
        raise argparse.ArgumentTypeError('resolution must be WIDTHxHEIGHT, between 320x180 and 7680x4320')

def metrics(rows,w,h):
    if len(rows)!=240 or any((int(r['Width']),int(r['Height']))!=(w,h) for r in rows):
        raise RuntimeError('Wrong frame count or requested resolution was not rendered')
    times=sorted(float(r['FrameMs']) for r in rows)
    raw_gpu=[float(r['GpuMs']) for r in rows]
    if not all(math.isfinite(x) and x>0 for x in times) or not all(math.isfinite(x) and x>=0 for x in raw_gpu):
        raise RuntimeError('Invalid frame metrics')
    gpu=[x for x in raw_gpu if x>0]
    mean=statistics.mean(times)
    tail=times[-max(1,math.ceil(len(times)*.01)):]
    return [len(rows),round(statistics.median(times),3),statistics.median(gpu) if gpu else '',
            round(1000/mean,2),round(1000/statistics.mean(tail),2)]

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('exe',nargs='?',type=Path,default=ROOT/'Dist/Windows/Ward.exe')
    parser.add_argument('--resolution',action='append',type=resolution)
    parser.add_argument('--runs',type=int,default=3)
    parser.add_argument('--quality',choices=['low','medium','high'],action='append')
    args=parser.parse_args()
    if not 1<=args.runs<=20:parser.error('--runs must be 1..20')
    exe=args.exe.resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    resolutions=args.resolution or [(1920,1080)]
    parent=ROOT/'Saved/Release'
    parent.mkdir(parents=True,exist_ok=True)
    folder=Path(tempfile.mkdtemp(prefix='Frames-',dir=parent))
    summary=[]
    qualities=args.quality or ["engine-default"]
    for w,h in resolutions:
      for quality in qualities:
        for i in range(args.runs):
            for hair in ([1,0] if i%2==0 else [0,1]):
                user=folder/f'{w}x{h}-{quality}-run{i}-{hair}'
                cmd=[str(exe),'-WardBench','-RenderOffscreen','-windowed',f'-ResX={w}',f'-ResY={h}',
                     '-ForceRes','-unattended','-NoSound',f'-UserDir={user}']
                if not hair:cmd.append('-WardNoHair')
                if quality!='engine-default':cmd.append(f'-WardBenchQuality={dict(low=0,medium=1,high=2)[quality]}')
                subprocess.run(cmd,check=True,timeout=240)
                with (user/'Saved/Bench.csv').open(encoding='utf-8-sig') as f:rows=list(csv.DictReader(f))
                item=[w,h,quality,i+1,hair,*metrics(rows,w,h)]
                summary.append(item)
                print(item,flush=True)
    dest=ROOT/'Dist/Groom1080.csv' if resolutions==[(1920,1080)] and qualities==['engine-default'] else ROOT/'Dist/GraphicsBenchmark.csv'
    dest.parent.mkdir(parents=True,exist_ok=True)
    with dest.open('w',newline='',encoding='utf-8-sig') as f:
        writer=csv.writer(f)
        writer.writerow(['Width','Height','Quality','Run','Hair','Frames','MedianFrameMs','MedianGPUMs','MeanFPS','Low1PctFPS'])
        writer.writerows(summary)

if __name__=='__main__':main()
