"""Compare two existing Groom1080 CSVs captured on the same machine, driver and settings."""
import argparse,csv,statistics,math
from pathlib import Path

def load(path):
    groups={0:[],1:[]}
    with Path(path).open(encoding="utf-8-sig") as source:
        for row in csv.DictReader(source):
            hair=int(row["Hair"])
            values=tuple(float(row[k]) for k in ("MedianFrameMs","MeanFPS","Low1PctFPS"))
            if hair not in groups or int(row["Frames"])!=240 or not all(math.isfinite(x) and x>0 for x in values):
                raise ValueError("Invalid benchmark rows; need 240 frames and positive metrics")
            groups[hair].append(values)
    if any(len(rows)!=3 for rows in groups.values()):
        raise ValueError("Expected 3 runs for each Groom setting")
    return {hair:tuple(statistics.median(col) for col in zip(*rows)) for hair,rows in groups.items()}

def compare(old,new):
    return [(hair,key,a,b,100*(b/a-1)) for hair in (0,1)
            for key,a,b in zip(("MedianFrameMs","MeanFPS","Low1PctFPS"),old[hair],new[hair])]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("ue58");p.add_argument("ue59")
    args=p.parse_args()
    print("Same-machine comparison only; negative FrameMs and positive FPS are improvements.")
    print("Hair,Metric,UE5.8,UE5.9,DeltaPct")
    for hair,key,a,b,delta in compare(load(args.ue58),load(args.ue59)):
        print(f"{hair},{key},{a:.3f},{b:.3f},{delta:.2f}")

if __name__=="__main__": main()
