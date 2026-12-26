"""Collect all 30 seeds and three match variants from the packaged game."""
from pathlib import Path
import csv
import json
import statistics
import subprocess
import tempfile
import sys

def validate(rows):
    remaining={(i,j) for i in range(30) for j in range(3)}
    elapsed=[]
    wins=[0,0,0]
    for row in rows:
        key=int(row['Run']),int(row['Variant'])
        a,b=int(row['Patient']),int(row['Medical'])
        t=float(row['Seconds'])
        if key not in remaining or int(row['Job'])!=key[0]%3:
            raise ValueError(f'重複または人物番号の不一致 {key}')
        if min(a,b)<0 or max(a,b)>7 or a==b==7 or not 0<t<=90 or (max(a,b)<7 and t<89.99):
            raise ValueError(f'終了条件を満たしていません {key} {a}-{b} {t}')
        remaining.remove(key)
        elapsed.append(t)
        wins[0 if a>b else 1 if a<b else 2]+=1
    if remaining:
        raise ValueError(f'試合結果が不足しています {len(remaining)}件')
    return dict(matches=len(elapsed),patient=wins[0],medical=wins[1],draw=wins[2],
                medianSeconds=statistics.median(elapsed))

def check(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        return validate(csv.DictReader(stream))

def run(exe):
    # Launch the real binary directly so the timeout applies to the simulation.
    with tempfile.TemporaryDirectory(prefix='WardSeries-') as scratch:
        subprocess.run([exe.resolve(),'-unattended','-RenderOffscreen','-windowed','-ResX=640',
                        '-ResY=360','-WardSeries','-NoSound','-UserDir='+scratch],timeout=240,check=True)
        return check(Path(scratch)/'Saved/Series.csv')

if __name__=='__main__':
    path=Path(sys.argv[1])
    print(json.dumps(check(path) if path.suffix.lower()=='.csv' else run(path),indent=2))
