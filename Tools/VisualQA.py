"""Capture and validate real UE screenshots; does not claim visual approval."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
from PIL import Image, ImageStat, ImageChops

VIEWS = ("front", "left", "rear", "right", "high", "low",
         "full-idle", "full-walk", "full-run", "impact")
SIZE = (1280, 720)

def expected():
    return [(p,j,v,f"Neck_P{p:02d}_J{j}_V{v:02d}.png")
            for p in range(6) for j in range(3) for v in range(len(VIEWS))]

def validate(saved):
    saved=Path(saved)
    marker=saved/"VisualQAComplete.txt"
    if (saved/"VisualQAError.txt").exists():
        raise RuntimeError((saved/"VisualQAError.txt").read_text())
    if not marker.is_file() or marker.read_text(encoding="utf-8-sig").strip()!=str(len(expected())):
        raise RuntimeError("Visual QA did not complete all 180 captures")
    shots=saved/"Screenshots/Windows"
    entries=[]
    for p,j,v,name in expected():
        shot=shots/name
        with Image.open(shot) as im:
            im.load()
            if im.format!="PNG" or im.size!=SIZE:
                raise RuntimeError(f"Invalid screenshot: {name}")
            gray=im.convert("L")
            if ImageStat.Stat(gray).stddev[0]<5:
                raise RuntimeError(f"Blank screenshot: {name}")
        entries.append(dict(portrait=p,uniform=j,view=VIEWS[v],file=str(shot.relative_to(saved)),
                            sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    if len({entry["sha256"] for entry in entries})!=len(entries):
        raise RuntimeError("Duplicate frames in visual QA")
    # File integrity, not evidence of correct anatomy or visual quality.
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,"screenshots":entries}

def compare(before_saved, after_saved):
    """Pixel differences for matched rendered views; never a subjective pass/fail."""
    before,after=validate(before_saved),validate(after_saved)
    results=[]
    for a,b in zip(before["screenshots"],after["screenshots"]):
        with Image.open(Path(before_saved)/a["file"]) as left, Image.open(Path(after_saved)/b["file"]) as right:
            diff=ImageChops.difference(left.convert("RGB"),right.convert("RGB"))
            stats=ImageStat.Stat(diff)
            results.append(dict(file=b["file"],meanAbsoluteError=round(sum(stats.mean)/3,4),
                                identical=a["sha256"]==b["sha256"],review="PENDING"))
    return {"visualReviewRequired":True,"count":len(results),"comparison":results}

def capture(exe, output):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():
        raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardVisualQA","-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate(output/"Saved")
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("exe",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--baseline",type=Path,help="Saved directory from a previous matching QA run")
    args=parser.parse_args()
    print(json.dumps(capture(args.exe,args.output),ensure_ascii=False))
    if args.baseline:
        report=compare(args.baseline,args.output/"Saved")
        (args.output/"comparison.json").write_text(json.dumps(report,indent=2),encoding="utf8")
