"""Capture and validate real UE screenshots; does not claim visual approval."""
from pathlib import Path
import argparse
import csv
import math
import hashlib
import json
import subprocess
from PIL import Image, ImageStat, ImageChops

VIEWS = ("front", "left", "rear", "right", "high", "low",
         "full-idle", "full-walk", "full-run", "impact", "left-45", "right-45")
LEGACY_VIEWS = VIEWS[:10]
SIZE = (1280, 720)

def expected(views=VIEWS):
    return [(p,j,v,f"Neck_P{p:02d}_J{j}_V{v:02d}.png")
            for p in range(6) for j in range(3) for v in range(len(views))]

def seam_metrics(saved, views=VIEWS):
    with (Path(saved)/"VisualSeam.csv").open(encoding="utf-8-sig",newline="") as f:
        rows=list(csv.DictReader(f))
    required={(p,j,v) for p,j,v,_ in expected(views)}
    observed=set()
    for row in rows:
        key=tuple(int(row[x]) for x in ("Portrait","Uniform","View"))
        if key in observed or key not in required:raise RuntimeError(f"Unexpected seam metrics: {key}")
        observed.add(key)
        gap,dot=float(row["MaxGapCm"]),float(row["MinNormalDot"])
        if (row["Valid"]!="1" or int(row["Samples"])<50 or not math.isfinite(gap) or
                not math.isfinite(dot) or not 0<=gap<=.05 or not .995<=dot<=1.0001):
            raise RuntimeError(f"Rendered seam geometry mismatch {key}: gap={gap}, dot={dot}")
    if observed!=required:raise RuntimeError("Incomplete seam metrics")
    return {"cases":len(rows),"maxGapCm":max(float(r["MaxGapCm"]) for r in rows),
            "minNormalDot":min(float(r["MinNormalDot"]) for r in rows)}

def exposure(image):
    # 全画面の輝度分布を記録する。意図した暗部を自動で不合格にはしない。
    hist=image.convert("L").histogram()
    pixels=sum(hist)
    return dict(mean=round(sum(k*n for k,n in enumerate(hist))/pixels,3),
                nearBlack=round(sum(hist[:5])/pixels,6),
                nearWhite=round(sum(hist[251:])/pixels,6))

def validate(saved, *, baseline=False):
    saved=Path(saved)
    marker=saved/"VisualQAComplete.txt"
    if (saved/"VisualQAError.txt").exists():
        raise RuntimeError((saved/"VisualQAError.txt").read_text())
    # 以前の180枚は比較元に限って読み込む。新規撮影では左右の斜めも必須。
    count = marker.read_text(encoding="utf-8-sig").strip() if marker.is_file() else ""
    views = LEGACY_VIEWS if baseline and count == str(len(expected(LEGACY_VIEWS))) else VIEWS
    cases = expected(views)
    if count != str(len(cases)):
        raise RuntimeError(f"Visual QA did not complete all {len(cases)} captures")
    shots=saved/"Screenshots/Windows"
    entries=[]
    for p,j,v,name in cases:
        shot=shots/name
        with Image.open(shot) as im:
            im.load()
            if im.format!="PNG" or im.size!=SIZE:
                raise RuntimeError(f"Invalid screenshot: {name}")
            light=exposure(im)
            gray=im.convert("L")
            if ImageStat.Stat(gray).stddev[0]<5:
                raise RuntimeError(f"Blank screenshot: {name}")
        entries.append(dict(portrait=p,uniform=j,view=VIEWS[v],exposure=light,file=str(shot.relative_to(saved)),
                            sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    if len({entry["sha256"] for entry in entries})!=len(entries):
        raise RuntimeError("Duplicate frames in visual QA")
    # File integrity, not evidence of correct anatomy or visual quality.
    return {"count":len(entries),"captureValidated":True,"seam":seam_metrics(saved, views),"visualReviewRequired":True,"screenshots":entries}

def compare(before_saved, after_saved):
    """Pixel differences for matched rendered views; never a subjective pass/fail."""
    before,after=validate(before_saved, baseline=True),validate(after_saved)
    results=[]
    # 旧版には斜めの2枚がないので、列挙順ではなく同じ人物・制服・視点で照合する。
    current = {row["file"]: row for row in after["screenshots"]}
    for a in before["screenshots"]:
        b = current[a["file"]]
        with Image.open(Path(before_saved)/a["file"]) as left, Image.open(Path(after_saved)/b["file"]) as right:
            diff=ImageChops.difference(left.convert("RGB"),right.convert("RGB"))
            stats=ImageStat.Stat(diff)
            results.append(dict(file=b["file"],meanAbsoluteError=round(sum(stats.mean)/3,4),
                                identical=a["sha256"]==b["sha256"],review="PENDING"))
    return {"visualReviewRequired":True,"count":len(results),"comparison":results,
            "legacyFraming":before["count"] != after["count"]}

ENV_VARIANTS=("night","brighter","emergency","dim","cinematic-rain","flashlight","reduced-effects")
ENV_VIEWS=("face","window","station","west-wing")

def validate_environment(saved):
    saved=Path(saved)
    if (saved/"EnvironmentQAComplete.txt").read_text(encoding="utf-8-sig").strip()!=str(len(ENV_VARIANTS)*len(ENV_VIEWS)):
        raise RuntimeError("Environment QA did not complete all 28 captures")
    entries=[]
    for i,mode in enumerate(ENV_VARIANTS):
        for j,view in enumerate(ENV_VIEWS):
            shot=saved/"Screenshots/Windows"/f"Env_M{i}_V{j}.png"
            with Image.open(shot) as im:
                im.load()
                if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                    raise RuntimeError(f"Invalid environment screenshot: {shot.name}")
                light=exposure(im)
            entries.append(dict(mode=mode,view=view,exposure=light,file=str(shot.relative_to(saved)),
                                sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,"screenshots":entries}

def capture_environment(exe,output):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardEnvironmentQA","-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=600,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate_environment(output/"Saved")
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

POSE_ACTIONS=("sit","stand","lie","roll","pickup")

def validate_pose(saved):
    saved=Path(saved)
    if (saved/"PoseQAComplete.txt").read_text(encoding="utf-8-sig").strip()!="90":
        raise RuntimeError("Pose QA did not complete all 90 captures")
    entries=[]
    for portrait in range(6):
        for a,action in enumerate(POSE_ACTIONS):
            for phase in range(3):
                shot=saved/"Screenshots/Windows"/f"Pose_P{portrait}_A{a}_T{phase}.png"
                with Image.open(shot) as im:
                    im.load()
                    if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                        raise RuntimeError(f"Invalid pose screenshot: {shot.name}")
                entries.append(dict(portrait=portrait,action=action,phase=phase*.5,file=str(shot.relative_to(saved)),
                                    sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,"screenshots":entries}

def capture_pose(exe,output):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardPoseQA","-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate_pose(output/"Saved")
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

FACILITY_SCENES=("consultation","dining","washroom","stairs","lift","exterior-day","exterior-night","consultation-dof")

def validate_facility(saved):
    saved=Path(saved)
    if (saved/"FacilityQAComplete.txt").read_text(encoding="utf-8-sig").strip()!="16":
        raise RuntimeError("Facility QA did not complete all 16 captures")
    entries=[]
    for i,scene in enumerate(FACILITY_SCENES):
        for j in range(2):
            shot=saved/"Screenshots/Windows"/f"Facility_M{i}_V{j}.png"
            with Image.open(shot) as im:
                im.load()
                if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                    raise RuntimeError(f"Invalid facility screenshot: {shot.name}")
            entries.append(dict(scene=scene,view=j,file=str(shot.relative_to(saved)),
                                sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    # DOF may look identical on unsupported hardware; this remains a visual-review issue.
    if any(entries[i]["sha256"]==entries[i+1]["sha256"] for i in range(0,len(entries),2)):
        raise RuntimeError("Duplicate facility views")
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,
            "previewOnly":True,"screenshots":entries}

def capture_facility(exe,output):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardFacilityQA","-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=600,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate_facility(output/"Saved")
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

HAND_POSES=("open","relaxed","grip")

def validate_hand(saved):
    saved=Path(saved)
    if (saved/"HandQAComplete.txt").read_text(encoding="utf-8-sig").strip()!="36":
        raise RuntimeError("Hand QA did not complete 36 captures")
    entries=[]
    for p in range(6):
        for m,pose in enumerate(HAND_POSES):
            for v in range(2):
                shot=saved/"Screenshots/Windows"/f"Hand_P{p}_M{m}_V{v}.png"
                with Image.open(shot) as im:
                    im.load()
                    if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                        raise RuntimeError(f"Invalid hand screenshot: {shot.name}")
                entries.append(dict(portrait=p,pose=pose,view=v,file=str(shot.relative_to(saved)),
                                    sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    if len({x["sha256"] for x in entries})!=len(entries):
        raise RuntimeError("Duplicate hand views")
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,
            "previewOnly":True,"screenshots":entries}

def capture_hand(exe,output):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardHandQA","-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=600,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate_hand(output/"Saved")
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

def capture(exe, output, skin_preview=False, face_study=False, side_part=False):
    if sum((skin_preview,face_study,side_part))>1:raise ValueError("Choose one comparison at a time")
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():
        raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        cmd=[str(exe),"-WardVisualQA","-RenderOffscreen","-windowed","-ResX=1280",
             "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"]
        if skin_preview:cmd.append("-WardSkinSSSPreview")
        if face_study:cmd.append("-WardFaceStudy")
        if side_part:cmd.append("-WardSidePart")
        subprocess.run(cmd,check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate(output/"Saved")
    if skin_preview:manifest["skinPreview"]=True
    if face_study:manifest["faceStudy"]=True
    if side_part:manifest["sidePart"]=True
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("exe",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--baseline",type=Path,help="Saved directory from a previous matching QA run")
    suite=parser.add_mutually_exclusive_group()
    suite.add_argument("--environment",action="store_true")
    suite.add_argument("--pose",action="store_true")
    suite.add_argument("--facility",action="store_true")
    suite.add_argument("--hand",action="store_true")
    suite.add_argument("--skin-preview",action="store_true")
    suite.add_argument("--face-study",action="store_true")
    suite.add_argument("--side-part",action="store_true")
    args=parser.parse_args()
    if (args.environment or args.pose or args.facility or args.hand) and args.baseline:parser.error("--baseline currently applies to character QA")
    print(json.dumps((capture_environment if args.environment else capture_pose if args.pose else capture_facility if args.facility else capture_hand if args.hand else lambda e,o:capture(e,o,args.skin_preview,args.face_study,args.side_part))(args.exe,args.output),ensure_ascii=False))
    if args.baseline:
        report=compare(args.baseline,args.output/"Saved")
        (args.output/"comparison.json").write_text(json.dumps(report,indent=2),encoding="utf8")
