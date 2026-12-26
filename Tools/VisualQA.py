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
         "full-idle", "full-walk", "full-run", "impact")
DETAIL_VIEWS=("brow","mouth-impact","hair-run","cloth-run","ankles-front","ankles-rear")
SIZE = (1280, 720)

def expected(details=False):
    views=range(len(VIEWS),len(VIEWS)+len(DETAIL_VIEWS)) if details else range(len(VIEWS))
    return [(p,j,v,f"Neck_P{p:02d}_J{j}_V{v:02d}.png")
            for p in range(6) for j in range(3) for v in views]

def seam_metrics(saved,details=False):
    with (Path(saved)/"VisualSeam.csv").open(encoding="utf-8-sig",newline="") as f:
        rows=list(csv.DictReader(f))
    required={(p,j,v) for p,j,v,_ in expected(details)}
    observed=set()
    for row in rows:
        key=tuple(int(row[x]) for x in ("Portrait","Uniform","View"))
        if key in observed or key not in required:raise RuntimeError(f"Unexpected seam metrics: {key}")
        observed.add(key)
        gap,dot=float(row["MaxGapCm"]),float(row["MinNormalDot"])
        if "MaxUVPixels" not in row:
            raise RuntimeError("Missing UV metrics. Recapture with the current QA build.")
        uv=float(row["MaxUVPixels"])
        if (row["Valid"]!="1" or int(row["Samples"])!=52 or not 0<=uv<=.01 or not math.isfinite(gap) or
                not math.isfinite(dot) or not 0<=gap<=.05 or not .995<=dot<=1.0001):
            raise RuntimeError(f"Rendered seam geometry mismatch {key}: gap={gap}, dot={dot}, uv={uv}")
    if observed!=required:raise RuntimeError("Incomplete seam metrics")
    return {"cases":len(rows),"maxGapCm":max(float(r["MaxGapCm"]) for r in rows),
            "maxUVPixels":max(float(r["MaxUVPixels"]) for r in rows),
            "minNormalDot":min(float(r["MinNormalDot"]) for r in rows)}

def validate(saved,details=False):
    saved=Path(saved)
    marker=saved/"VisualQAComplete.txt"
    if (saved/"VisualQAError.txt").exists():
        raise RuntimeError((saved/"VisualQAError.txt").read_text())
    if not marker.is_file() or marker.read_text(encoding="utf-8-sig").strip()!=str(len(expected(details))):
        raise RuntimeError(f"Visual QA did not complete all {len(expected(details))} captures")
    shots=saved/"Screenshots/Windows"
    entries=[]
    for p,j,v,name in expected(details):
        shot=shots/name
        with Image.open(shot) as im:
            im.load()
            if im.format!="PNG" or im.size!=SIZE:
                raise RuntimeError(f"Invalid screenshot: {name}")
            gray=im.convert("L")
            if ImageStat.Stat(gray).stddev[0]<5:
                raise RuntimeError(f"Blank screenshot: {name}")
        entries.append(dict(portrait=p,uniform=j,exposure=exposure(gray),view=(VIEWS+DETAIL_VIEWS)[v],file=str(shot.relative_to(saved)),
                            sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    # 口元だけを写すと衣装違いでも同一画像になり得る。同じ人物・衣装の別視点は区別する。
    if len({(entry["sha256"],entry["portrait"] if details else None,
             entry["uniform"] if details else None) for entry in entries})!=len(entries):
        raise RuntimeError("Duplicate frames in visual QA")
    # File integrity, not evidence of correct anatomy or visual quality.
    return {"count":len(entries),"captureValidated":True,"seam":seam_metrics(saved,details),"visualReviewRequired":True,"screenshots":entries}

def compare(before_saved, after_saved, details=False):
    """Pixel differences for matched rendered views; never a subjective pass/fail."""
    before,after=validate(before_saved,details),validate(after_saved,details)
    return compare_views(before_saved,after_saved,before,after)

def compare_views(before_saved,after_saved,before,after):
    results=[]
    for a,b in zip(before["screenshots"],after["screenshots"],strict=True):
        if a["file"]!=b["file"]:
            raise RuntimeError("Cannot compare different views")
        with Image.open(Path(before_saved)/a["file"]) as left, Image.open(Path(after_saved)/b["file"]) as right:
            diff=ImageChops.difference(left.convert("RGB"),right.convert("RGB"))
            stats=ImageStat.Stat(diff)
            results.append(dict(file=b["file"],meanAbsoluteError=round(sum(stats.mean)/3,4),
                                identical=a["sha256"]==b["sha256"],review="PENDING"))
    return {"visualReviewRequired":True,"count":len(results),"comparison":results}

ENV_VARIANTS=("night","brighter","emergency","dim","cinematic-rain","flashlight","reduced-effects")
ENV_VIEWS=("face","window","station")

def exposure(image):
    """8ビットの出力輝度から極端な暗部・明部を記録。演出上の黒・白は失敗判定に使わない。"""
    hist=image.convert("L").histogram()
    n=sum(hist)
    def percentile(p):
        cumulative=0
        for level,count in enumerate(hist):
            cumulative+=count
            if cumulative>=p*n:return level
    return dict(nearBlackPct=round(100*sum(hist[:5])/n,4),nearWhitePct=round(100*sum(hist[251:])/n,4),
                p01=percentile(.01),p50=percentile(.5),p99=percentile(.99))


def material_stats(saved):
    with (Path(saved)/"EnvironmentMaterials.csv").open(encoding="utf-8-sig",newline="") as f:
        rows=list(csv.DictReader(f))
    if len(rows)!=1 or set(rows[0])!={"Requests","Distinct"}:
        raise RuntimeError("Missing environment material counters")
    requests,distinct=int(rows[0]["Requests"]),int(rows[0]["Distinct"])
    if not 0<distinct<=requests:
        raise RuntimeError("Invalid material reuse data")
    return dict(partRequests=requests,distinctPaints=distinct,reuses=requests-distinct)


def validate_environment(saved):
    saved=Path(saved)
    if (saved/"EnvironmentQAComplete.txt").read_text(encoding="utf-8-sig").strip()!="21":
        raise RuntimeError("Environment QA did not complete all 21 captures")
    entries=[]
    for i,mode in enumerate(ENV_VARIANTS):
        for j,view in enumerate(ENV_VIEWS):
            shot=saved/"Screenshots/Windows"/f"Env_M{i}_V{j}.png"
            with Image.open(shot) as im:
                im.load()
                if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                    raise RuntimeError(f"Invalid environment screenshot: {shot.name}")
                brightness=exposure(im)
            entries.append(dict(mode=mode,view=view,exposure=brightness,file=str(shot.relative_to(saved)),
                                sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,
            "materialCache":material_stats(saved),"screenshots":entries}

def capture_environment(exe,output,light_preview=False):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardEnvironmentQA",*(["-WardLightPreview"] if light_preview else []),"-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=600,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate_environment(output/"Saved")
    manifest["lightPreview"]=light_preview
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

def validate_door(saved):
    saved=Path(saved)
    if (saved/"DoorQAError.txt").exists():
        raise RuntimeError((saved/"DoorQAError.txt").read_text(encoding="utf-8-sig"))
    if (saved/"DoorQAComplete.txt").read_text(encoding="utf-8-sig").strip()!="54":
        raise RuntimeError("Incomplete sliding door preview")
    entries=[]
    for p in range(6):
        for j in range(3):
            phases=set()
            for phase in range(3):
                shot=saved/"Screenshots/Windows"/f"Door_P{p}_J{j}_T{phase}.png"
                with Image.open(shot) as im:
                    im.load()
                    if im.format!="PNG" or im.size!=SIZE or ImageStat.Stat(im.convert("L")).stddev[0]<5:
                        raise RuntimeError(f"Invalid door screenshot: {shot.name}")
                    phases.add(hashlib.sha256(im.convert("RGB").tobytes()).digest())
                entries.append(dict(portrait=p,uniform=j,phase=phase*.5,file=str(shot.relative_to(saved)),
                                    sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),review="PENDING"))
            if len(phases)!=3:raise RuntimeError("Duplicate sliding door phases")
    return dict(count=len(entries),captureValidated=True,visualReviewRequired=True,previewOnly=True,screenshots=entries)

def capture_door(exe,output):
    return capture_pose(exe,output,door=True)

def capture_pose(exe,output,door=False):
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        subprocess.run([str(exe),"-WardPoseQA",*(["-WardDoorShots"] if door else []),"-RenderOffscreen","-windowed","-ResX=1280",
                        "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"],
                       check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=(validate_door if door else validate_pose)(output/"Saved")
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

def compare_stages(previous, current):
    # 同じ構図だけを比較。首・人物以外も前回の全画像を読み直し、欠損を見逃さない。
    groups={}
    for name,validate_group in (("VisualQA",validate),("EnvironmentQA",validate_environment),
                                ("PoseQA",validate_pose),("FacilityQA",validate_facility),("HandQA",validate_hand)):
        left=Path(previous)/name/"Saved"
        right=Path(current)/name/"Saved"
        groups[name]=compare_views(left,right,validate_group(left),validate_group(right))
    return {"visualReviewRequired":True,"groups":groups,"count":sum(g["count"] for g in groups.values())}

def capture(exe, output, skin_preview=False, *, details=False, face_details=False, secondary=False, socks=False, side_part=False, ground=False):
    if side_part and secondary:
        raise ValueError("Alternate hairstyle has no matching secondary strands")
    exe=Path(exe).resolve()
    output=Path(output).resolve()
    if not exe.is_file():
        raise FileNotFoundError(exe)
    output.mkdir(parents=True,exist_ok=False)
    with (output/"run.log").open("wb") as log:
        cmd=[str(exe),"-WardVisualQA","-RenderOffscreen","-windowed","-ResX=1280",
             "-ResY=720","-ForceRes","-unattended","-NoSound",f"-UserDir={output}"]
        if skin_preview:cmd.append("-WardSkinSSSPreview")
        if details:cmd.append("-WardDetailShots")
        if face_details:cmd.append("-WardFaceDetails")
        if secondary:cmd.append("-WardSecondaryMotion")
        if socks:cmd.append("-WardSockPreview")
        if side_part:cmd.append("-WardSidePart")
        if ground:cmd.append("-WardGroundPreview")
        subprocess.run(cmd,check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate(output/"Saved",details)
    manifest.update(detailShots=details,faceDetails=face_details,secondaryMotion=secondary,socks=socks,sidePart=side_part,groundPreview=ground)
    manifest["skinPreview"]=skin_preview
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
    suite.add_argument("--door",action="store_true")
    suite.add_argument("--facility",action="store_true")
    suite.add_argument("--hand",action="store_true")
    parser.add_argument("--skin-preview",action="store_true")
    parser.add_argument("--detail-shots",action="store_true",help="108 close-ups instead of the 180 standard views")
    parser.add_argument("--face-details",action="store_true")
    parser.add_argument("--secondary-motion",action="store_true")
    parser.add_argument("--socks",action="store_true")
    parser.add_argument("--side-part",action="store_true",help="Alternate fitted groom for portrait 0")
    parser.add_argument("--light-preview",action="store_true",help="Bounded exposure and fill lights in environment QA only")
    parser.add_argument("--ground-preview",action="store_true",help="Test dynamic foot grounding")
    args=parser.parse_args()
    alternate=next((fn for enabled,fn in [(args.environment,capture_environment),(args.pose,capture_pose),
                    (args.facility,capture_facility),(args.hand,capture_hand),(args.door,capture_door)] if enabled),None)
    if args.light_preview and not args.environment:
        parser.error("--light-preview requires --environment")
    if alternate:
        if (args.baseline and not args.environment) or args.skin_preview or args.detail_shots or args.face_details or args.secondary_motion or args.socks or args.side_part or args.ground_preview:
            parser.error("Incompatible QA suite or baseline")
        result=alternate(args.exe,args.output,light_preview=args.light_preview) if args.environment else alternate(args.exe,args.output)
    else:
        result=capture(args.exe,args.output,args.skin_preview,details=args.detail_shots,
                       face_details=args.face_details,secondary=args.secondary_motion,socks=args.socks,
                       side_part=args.side_part,ground=args.ground_preview)
    print(json.dumps(result,ensure_ascii=False))
    if args.baseline:
        if args.environment:
            report=compare_views(args.baseline,args.output/"Saved",validate_environment(args.baseline),result)
        else:
            report=compare(args.baseline,args.output/"Saved",args.detail_shots)
        (args.output/"comparison.json").write_text(json.dumps(report,indent=2),encoding="utf8")
