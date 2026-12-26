"""Compare the same fixed-step 6-player sequence with and without strand rendering."""
import csv,subprocess,statistics,tempfile,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
from EnginePath import project_version
version=project_version()
output=root/'Dist' if version=='5.8' else root/'Dist'/f'UE_{version}'
output.mkdir(parents=True,exist_ok=True)
exe=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else output/'Windows/Ward.exe'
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
        assert len(rows)==240 and all((r['Width'],r['Height'])==('1920','1080') for r in rows)
        times=sorted(float(r['FrameMs']) for r in rows)
        gpu=[float(r['GpuMs']) for r in rows if float(r['GpuMs'])>0]
        median=statistics.median(gpu) if gpu else None
        item=[i+1,hair,len(rows),round(statistics.median(times),3),median,round(1000/statistics.mean(times),2),round(1000/statistics.mean(times[-3:]),2)]
        summary.append(item)
        print(item,flush=True)
with (output/'Groom1080.csv').open('w',newline='',encoding='utf-8-sig') as f:
    w=csv.writer(f);w.writerow(['Run','Hair','Frames','MedianFrameMs','MedianGPUMs','MeanFPS','Low1PctFPS']);w.writerows(summary)
