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

def paired_metrics(full,reduced,w,h):
    """同じ240フレームを比較。FrameMs は経過時間であり、CPU 専有時間ではない。"""
    def samples(rows):
        if len(rows)!=240:
            raise RuntimeError('Expected 240 frames after warmup')
        if any('ReducedTorsos' not in row for row in rows):
            raise RuntimeError('Missing ReducedTorsos in Bench.csv. Rebuild Ward with torso counters.')
        try:
            frames=[int(row['Frame']) for row in rows]
            counts=[int(row['ReducedTorsos']) for row in rows]
            times=sorted(float(row['FrameMs']) for row in rows)
            gpu=[float(row.get('GpuMs') or 0) for row in rows]
            sizes={(int(row['Width']),int(row['Height'])) for row in rows}
        except (ValueError,TypeError,KeyError) as exc:
            raise RuntimeError('Invalid Bench.csv frame or ReducedTorsos counter') from exc
        if frames!=list(range(45,285)) or sizes!={(w,h)}:
            raise RuntimeError('Expected frames 45..284 in order at the requested resolution')
        # 操作中の1人は常に通常版。軽量化できるのは残り5人のみ。
        if any(not 0<=n<=5 for n in counts):
            raise RuntimeError('ReducedTorsos must be between 0 and 5')
        if any(not math.isfinite(t) or t<=0 for t in times) or any(not math.isfinite(t) or t<0 for t in gpu):
            raise RuntimeError('Invalid frame metrics')
        tail=times[-math.ceil(len(times)*.01):]
        return counts,gpu,dict(MedianFrameMs=statistics.median(times),
                               MeanFPS=1000/statistics.mean(times),Low1PctFPS=1000/statistics.mean(tail))

    reference,full_gpu,a=samples(full)
    counts,reduced_gpu,b=samples(reduced)
    if any(reference):
        raise RuntimeError('ReducedTorsos must stay zero with -WardFullTorso')
    if not any(counts):
        raise RuntimeError('ReducedTorsos stayed zero. No torso LOD change was measured.')
    # GPU 計測非対応のゼロ値を除き、両条件で有効な同一フレームのみ比較する。
    common=[(x,y) for x,y in zip(full_gpu,reduced_gpu) if x>0 and y>0]
    a['MedianGPUMs']=statistics.median(x for x,_ in common) if common else None
    b['MedianGPUMs']=statistics.median(y for _,y in common) if common else None
    result=dict(Frames=len(counts),ReducedFrames=sum(n>0 for n in counts),
                ReducedActorFrames=sum(counts),PairedGPUFrames=len(common))
    for key in a:
        digits=2 if key.endswith('FPS') else 3
        # 差分の符号はすべて軽量版−通常版。丸める前の測定値を使う。
        result['Full'+key]=round(a[key],digits) if a[key] is not None else ''
        result['Reduced'+key]=round(b[key],digits) if b[key] is not None else ''
        result['Delta'+key]=round(b[key]-a[key],digits) if a[key] is not None else ''
    return result

def run_frames(exe,user,w,h,quality,hair,full=False):
    cmd=[str(exe),'-WardBench','-RenderOffscreen','-windowed',f'-ResX={w}',f'-ResY={h}',
         '-ForceRes','-unattended','-NoSound',f'-UserDir={user}']
    if not hair:cmd.append('-WardNoHair')
    if quality!='engine-default':cmd.append(f'-WardBenchQuality={dict(low=0,medium=1,high=2)[quality]}')
    if full:cmd.append('-WardFullTorso')
    subprocess.run(cmd,check=True,timeout=240)
    with (user/'Saved/Bench.csv').open(encoding='utf-8-sig',newline='') as f:
        return list(csv.DictReader(f))

def compare_torso(exe,folder,resolutions,runs):
    summary=[]
    for w,h in resolutions:
        for i in range(runs):
            for hair in ([1,0] if i%2==0 else [0,1]):
                # 同じ髪・画質・解像度で連続計測。各髪設定の先行条件を次回反転。
                first_full=bool(hair) != bool(i%2)
                rows={}
                paths={}
                for full in (first_full,not first_full):
                    variant='full' if full else 'reduced'
                    user=folder/f'{w}x{h}-low-run{i}-{hair}-{variant}'
                    user.mkdir(exist_ok=False)
                    paths[full]=str(user/'Saved/Bench.csv')
                    rows[full]=run_frames(exe,user,w,h,'low',hair,full)
                result=dict(Width=w,Height=h,Quality='low',Run=i+1,Hair=hair,
                            First='full' if first_full else 'reduced',FullCSV=paths[True],ReducedCSV=paths[False])
                result.update(paired_metrics(rows[True],rows[False],w,h))
                summary.append(result)
                print(result,flush=True)
    # すべてのペアが成立してから公開。従来の髪・画質ベンチ結果は保持する。
    report=folder/'TorsoBenchmark.csv'
    with report.open('x',newline='',encoding='utf-8-sig') as f:
        writer=csv.DictWriter(f,fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)
    dest=ROOT/'Dist'/report.name
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as temp:
        staging=Path(temp.name)
        temp.write(report.read_bytes())
    try:
        staging.replace(dest)
    finally:
        staging.unlink(missing_ok=True)
    print(report,flush=True)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('exe',nargs='?',type=Path,default=ROOT/'Dist/Windows/Ward.exe')
    parser.add_argument('--resolution',action='append',type=resolution)
    parser.add_argument('--runs',type=int,default=3)
    parser.add_argument('--quality',choices=['low','medium','high'],action='append')
    parser.add_argument('--compare-torso',action='store_true',
                        help='低画質で胴体LODを比較。差分は軽量版から通常版を引いた値')
    args=parser.parse_args()
    if not 1<=args.runs<=20:parser.error('--runs must be 1..20')
    if args.compare_torso and args.quality and set(args.quality)!={'low'}:
        parser.error('--compare-torso requires --quality low')
    exe=args.exe.resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    resolutions=args.resolution or [(1920,1080)]
    parent=ROOT/'Saved/Release'
    parent.mkdir(parents=True,exist_ok=True)
    folder=Path(tempfile.mkdtemp(prefix='Frames-',dir=parent))
    if args.compare_torso:
        return compare_torso(exe,folder,list(dict.fromkeys(resolutions)),args.runs)
    summary=[]
    qualities=args.quality or ["engine-default"]
    for w,h in resolutions:
      for quality in qualities:
        for i in range(args.runs):
            for hair in ([1,0] if i%2==0 else [0,1]):
                user=folder/f'{w}x{h}-{quality}-run{i}-{hair}'
                rows=run_frames(exe,user,w,h,quality,hair)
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
