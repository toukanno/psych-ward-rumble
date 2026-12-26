"""Capture and validate real UE screenshots; does not claim visual approval."""
from pathlib import Path
from io import BytesIO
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
THROW_VIEWS=("throw-windup","throw-release","throw-follow","throw-rear")
SIZE = (1280, 720)

def check_marker(saved,suite,count):
    # 完了ファイルが残っていても、UE 側のエラーがあれば採用しない。
    error=saved/f"{suite}Error.txt"
    if error.exists():
        raise RuntimeError(error.read_text(encoding="utf-8-sig"))
    marker=saved/f"{suite}Complete.txt"
    if not marker.is_file() or marker.read_text(encoding="utf-8-sig").strip()!=str(count):
        raise RuntimeError(f"{suite} did not complete all {count} captures")

def screenshot(saved,name,*,meter=False,**labels):
    # デコード中のファイル差し替えを避け、記録したハッシュと同じバイト列を検査する。
    shot=saved/"Screenshots/Windows"/name
    data=shot.read_bytes()
    with Image.open(BytesIO(data)) as image:
        if image.format!="PNG" or image.size!=SIZE:
            raise RuntimeError(f"Invalid screenshot: {name}")
        rgb=image.convert("RGB")
        gray=rgb.convert("L")
        if ImageStat.Stat(gray).stddev[0]<5:
            raise RuntimeError(f"Blank screenshot: {name}")
        if meter:
            labels["exposure"]=exposure(gray)
        return dict(**labels,file=str(shot.relative_to(saved)),review="PENDING",
                    sha256=hashlib.sha256(data).hexdigest(),
                    rgbSha256=hashlib.sha256(rgb.tobytes()).hexdigest())

def expected(details=False,*,throws=False):
    if details and throws:
        raise ValueError("Detail and throw shots are different capture modes")
    # UE側のShot番号をCSV、PNG、マニフェストのすべてで共有する。
    start=len(VIEWS)+len(DETAIL_VIEWS) if throws else len(VIEWS) if details else 0
    count=len(THROW_VIEWS) if throws else len(DETAIL_VIEWS) if details else len(VIEWS)
    return [(p,j,v,f"Neck_P{p:02d}_J{j}_V{v:02d}.png")
            for p in range(6) for j in range(3) for v in range(start,start+count)]

def seam_metrics(saved,details=False,*,throws=False,torso_preview=False,require_torso_column=False):
    with (Path(saved)/"VisualSeam.csv").open(encoding="utf-8-sig",newline="") as f:
        reader=csv.DictReader(f)
        columns=(reader.fieldnames or []).count("ReducedTorso")
        if columns>1 or ((torso_preview or require_torso_column) and columns!=1):
            raise RuntimeError("Expected one ReducedTorso column. Recapture with the current QA build.")
        rows=list(reader)
    required={(p,j,v) for p,j,v,_ in expected(details,throws=throws)}
    observed=set()
    for row in rows:
        key=tuple(int(row[x]) for x in ("Portrait","Uniform","View"))
        if key in observed or key not in required:raise RuntimeError(f"Unexpected seam metrics: {key}")
        observed.add(key)
        # 旧版の通常撮影だけ列の欠如を許可。途中で通常メッシュへ戻った試着は失敗とする。
        if None in row or row.get("ReducedTorso","0")!=("1" if torso_preview else "0"):
            raise RuntimeError(f"Unexpected ReducedTorso at {key}: {row.get('ReducedTorso')!r}")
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

def validate(saved,details=False,*,throws=False,torso_preview=False):
    saved=Path(saved)
    cases=expected(details,throws=throws)
    check_marker(saved,"VisualQA",len(cases))
    entries=[screenshot(saved,name,meter=True,portrait=p,uniform=j,view=(VIEWS+DETAIL_VIEWS+THROW_VIEWS)[v])
             for p,j,v,name in cases]
    # 口元だけを写すと衣装違いでも同一画像になり得る。同じ人物・衣装の別視点は区別する。
    closeup=details or throws
    if len({(entry["rgbSha256"],entry["portrait"] if closeup else None,
             entry["uniform"] if closeup else None) for entry in entries})!=len(entries):
        raise RuntimeError("Duplicate frames in visual QA")
    # File integrity, not evidence of correct anatomy or visual quality.
    return {"count":len(entries),"captureValidated":True,"torsoPreview":torso_preview,
            "seam":seam_metrics(saved,details,throws=throws,torso_preview=torso_preview),
            "visualReviewRequired":True,"screenshots":entries}

def compare(before_saved, after_saved, details=False,*,throws=False,torso_preview=False):
    """Pixel differences for matched rendered views; never a subjective pass/fail."""
    # 比較元の通常描画と、同じ構図の軽量描画を別々の条件で検査する。
    before=validate(before_saved,details,throws=throws)
    after=validate(after_saved,details,throws=throws,torso_preview=torso_preview)
    report=compare_views(before_saved,after_saved,before,after)
    if torso_preview:
        report["mode"]="full-vs-reduced-torso"
    return report

def compare_views(before_saved,after_saved,before,after):
    def read_verified(saved,entry):
        data=(Path(saved)/entry["file"]).read_bytes()
        if hashlib.sha256(data).hexdigest()!=entry["sha256"]:
            raise RuntimeError(f"Screenshot changed after validation: {entry['file']}")
        with Image.open(BytesIO(data)) as image:
            return image.convert("RGB")

    results=[]
    for a,b in zip(before["screenshots"],after["screenshots"],strict=True):
        if a["file"]!=b["file"]:
            raise RuntimeError("Cannot compare different views")
        with read_verified(before_saved,a) as left, read_verified(after_saved,b) as right:
            diff=ImageChops.difference(left,right)
            stats=ImageStat.Stat(diff)
            # 圧縮設定や PNG 付帯情報の違いを描画差と誤認しない。丸め前の微小差も残す。
            results.append(dict(file=b["file"],meanAbsoluteError=round(sum(stats.mean)/3,4),
                                identical=diff.getbbox() is None,review="PENDING",
                                beforeSha256=a["sha256"],afterSha256=b["sha256"]))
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
    check_marker(saved,"EnvironmentQA",len(ENV_VARIANTS)*len(ENV_VIEWS))
    entries=[]
    for i,mode in enumerate(ENV_VARIANTS):
        # 設定違いで同じ出力はあり得るが、顔・窓・受付の構図は異なる。
        views=[screenshot(saved,f"Env_M{i}_V{j}.png",meter=True,mode=mode,view=view)
               for j,view in enumerate(ENV_VIEWS)]
        if len({row["rgbSha256"] for row in views})!=len(views):
            raise RuntimeError(f"Duplicate environment views: {mode}")
        entries.extend(views)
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
    check_marker(saved,"PoseQA",6*len(POSE_ACTIONS)*3)
    entries=[]
    for portrait in range(6):
        for a,action in enumerate(POSE_ACTIONS):
            # 始終姿勢の一致は許容し、同一フレームのまま進まない場合を検出する。
            phases=[screenshot(saved,f"Pose_P{portrait}_A{a}_T{phase}.png",portrait=portrait,
                               action=action,phase=phase*.5) for phase in range(3)]
            if len({row["rgbSha256"] for row in phases})==1:
                raise RuntimeError(f"Frozen pose: {portrait}, {action}")
            entries.extend(phases)
    return {"count":len(entries),"captureValidated":True,"visualReviewRequired":True,"screenshots":entries}

def validate_door(saved):
    saved=Path(saved)
    check_marker(saved,"DoorQA",54)
    entries=[]
    for p in range(6):
        for j in range(3):
            phases=[screenshot(saved,f"Door_P{p}_J{j}_T{phase}.png",portrait=p,uniform=j,phase=phase*.5)
                    for phase in range(3)]
            if len({row["rgbSha256"] for row in phases})!=3:
                raise RuntimeError("Duplicate sliding door phases")
            entries.extend(phases)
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
    check_marker(saved,"FacilityQA",len(FACILITY_SCENES)*2)
    entries=[screenshot(saved,f"Facility_M{i}_V{j}.png",scene=scene,view=j)
             for i,scene in enumerate(FACILITY_SCENES) for j in range(2)]
    # DOF may look identical on unsupported hardware; this remains a visual-review issue.
    if any(entries[i]["rgbSha256"]==entries[i+1]["rgbSha256"] for i in range(0,len(entries),2)):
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
    check_marker(saved,"HandQA",6*len(HAND_POSES)*2)
    entries=[screenshot(saved,f"Hand_P{p}_M{m}_V{v}.png",portrait=p,pose=pose,view=v)
             for p in range(6) for m,pose in enumerate(HAND_POSES) for v in range(2)]
    if len({x["rgbSha256"] for x in entries})!=len(entries):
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

def verify_manifest(folder,result,flags):
    # 前回撮影時の記録と照合する。PNG を別の正しい画像に差し替えた場合も検出する。
    manifest=json.loads((folder/"manifest.json").read_text(encoding="utf8"))
    if (not isinstance(manifest,dict) or manifest.get("captureValidated") is not True or
            manifest.get("count")!=result["count"] or not isinstance(manifest.get("screenshots"),list) or
            len(manifest["screenshots"])!=result["count"] or
            any(manifest.get(key,False) is not value for key,value in flags.items())):
        raise RuntimeError(f"Invalid capture manifest or preview flags: {folder.name}")
    for recorded,actual in zip(manifest["screenshots"],result["screenshots"],strict=True):
        # 過去の記録にない rgbSha256 やレビュー進捗は比較対象外。
        if not isinstance(recorded,dict) or any(
                recorded.get(key)!=value for key,value in actual.items()
                if key not in ("rgbSha256","review","exposure")):
            raise RuntimeError(f"Capture manifest mismatch: {folder.name}/{actual['file']}")


def verify_pair_report(stage,groups,label,source,target,mode):
    # 同じ構図でも、別の実行や別の試着条件の比較結果は採用しない。
    report=json.loads((stage/f"{label}Comparison.json").read_text(encoding="utf8"))
    before=groups[source]["screenshots"]
    after=groups[target]["screenshots"]
    if (not isinstance(report,dict) or report.get("mode")!=mode or
            report.get("visualReviewRequired") is not True or len(before)!=len(after) or
            report.get("count")!=len(before) or not isinstance(report.get("comparison"),list) or
            len(report["comparison"])!=len(before)):
        raise RuntimeError(f"Incomplete {label.lower()} comparison")
    changed=False
    for row,a,b in zip(report["comparison"],before,after,strict=True):
        same=a["rgbSha256"]==b["rgbSha256"]
        if (not isinstance(row,dict) or row.get("file")!=a["file"] or a["file"]!=b["file"] or
                row.get("beforeSha256")!=a["sha256"] or row.get("afterSha256")!=b["sha256"] or
                row.get("identical") is not same):
            raise RuntimeError(f"{label} comparison mismatch: {a['file']}")
        changed |= not same
    return changed


def verify_detail_report(stage,groups):
    if not verify_pair_report(stage,groups,"Detail","DetailBefore","DetailAfter","preview-flags-same-build"):
        raise RuntimeError("No pixel change in any of the detail QA pairs")


def verify_torso_report(stage,groups):
    # 同じ実行ファイルが通常側で0、軽量側で1を出力したことを確認する。
    # 軽量化後も画素が一致する場合があるため、変化量自体は合否に使わない。
    seam_metrics(stage/"VisualQA/Saved",require_torso_column=True)
    seam_metrics(stage/"TorsoQA/Saved",torso_preview=True)
    verify_pair_report(stage,groups,"Torso","VisualQA","TorsoQA","full-vs-reduced-torso")


def stage_captures(stage,*,baseline=False):
    stage=Path(stage)
    validators={"VisualQA":validate,"EnvironmentQA":validate_environment,
                "PoseQA":validate_pose,"FacilityQA":validate_facility,"HandQA":validate_hand}
    # 旧版の比較元に限り、撮影群のディレクトリごと存在しない場合だけ省略を許す。
    if not baseline or (stage/"DoorQA").exists():
        validators["DoorQA"]=validate_door
    if not baseline or (stage/"ThrowQA").exists():
        validators["ThrowQA"]=lambda saved:validate(saved,throws=True)
    if not baseline or (stage/"TorsoQA").exists() or (stage/"TorsoComparison.json").exists():
        validators["TorsoQA"]=lambda saved:validate(saved,torso_preview=True)
    if not baseline or any((stage/name).exists() for name in ("DetailBefore","DetailAfter","DetailComparison.json")):
        validators["DetailBefore"]=validators["DetailAfter"]=lambda saved:validate(saved,True)
    groups={}
    for name,validator in validators.items():
        folder=stage/name
        result=validator(folder/"Saved")
        flags={}
        if name in ("VisualQA","ThrowQA","TorsoQA","DetailBefore","DetailAfter"):
            preview=name=="DetailAfter"
            flags=dict(detailShots=name.startswith("Detail"),throwShots=name=="ThrowQA",
                       faceDetails=preview,secondaryMotion=preview,socks=preview,
                       skinPreview=False,sidePart=False,groundPreview=False,torsoPreview=name=="TorsoQA")
        elif name=="EnvironmentQA":
            flags["lightPreview"]=False
        verify_manifest(folder,result,flags)
        groups[name]=result
    if not baseline:
        verify_detail_report(stage,groups)
    if "TorsoQA" in groups:
        verify_torso_report(stage,groups)
    return groups


def compare_stages(previous, current):
    # 詳細の追加表現が無効な画像と有効な画像を、前回の同条件とのみ比較する。
    if Path(previous).resolve()==Path(current).resolve():
        raise RuntimeError("Baseline and current capture stages must differ")
    old=stage_captures(previous,baseline=True)
    new=stage_captures(current)
    groups={}
    for name in old:
        left=Path(previous)/name/"Saved"
        right=Path(current)/name/"Saved"
        groups[name]=compare_views(left,right,old[name],new[name])
    return {"visualReviewRequired":True,"groups":groups,"count":sum(g["count"] for g in groups.values()),
            "missingFromBaseline":sorted(set(new)-set(old)),
            "captureCount":sum(g["count"] for g in new.values())}

def capture(exe, output, skin_preview=False, *, details=False, throws=False, face_details=False, secondary=False, socks=False, side_part=False, ground=False, torso_preview=False):
    if details and throws:
        raise ValueError("Detail and throw shots are different capture modes")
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
        if throws:cmd.append("-WardThrowShots")
        if face_details:cmd.append("-WardFaceDetails")
        if secondary:cmd.append("-WardSecondaryMotion")
        if socks:cmd.append("-WardSockPreview")
        if side_part:cmd.append("-WardSidePart")
        if ground:cmd.append("-WardGroundPreview")
        if torso_preview:cmd.append("-WardTorsoPreview")
        subprocess.run(cmd,check=True,timeout=900,stdout=log,stderr=subprocess.STDOUT)
    manifest=validate(output/"Saved",details,throws=throws,torso_preview=torso_preview)
    manifest.update(detailShots=details,faceDetails=face_details,secondaryMotion=secondary,socks=socks,sidePart=side_part,groundPreview=ground)
    manifest["skinPreview"]=skin_preview
    manifest["torsoPreview"]=torso_preview
    if throws:manifest["throwShots"]=True
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
    return manifest

def main():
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
    suite.add_argument("--detail-shots",action="store_true",help="108 close-ups instead of the 180 standard views")
    suite.add_argument("--throw-shots",action="store_true",help="72 shoulder close-ups during throws")
    parser.add_argument("--face-details",action="store_true")
    parser.add_argument("--secondary-motion",action="store_true")
    parser.add_argument("--socks",action="store_true")
    parser.add_argument("--side-part",action="store_true",help="Alternate fitted groom for portrait 0")
    parser.add_argument("--light-preview",action="store_true",help="Bounded exposure and fill lights in environment QA only")
    parser.add_argument("--ground-preview",action="store_true",help="Test dynamic foot grounding")
    parser.add_argument("--torso-preview",action="store_true",help="Compare reduced torsos with a full-detail --baseline")
    args=parser.parse_args()
    alternate=next((fn for enabled,fn in [(args.environment,capture_environment),(args.pose,capture_pose),
                    (args.facility,capture_facility),(args.hand,capture_hand),(args.door,capture_door)] if enabled),None)
    if args.light_preview and not args.environment:
        parser.error("--light-preview requires --environment")
    if alternate:
        if (args.baseline and not args.environment) or args.skin_preview or args.detail_shots or args.face_details or args.secondary_motion or args.socks or args.side_part or args.ground_preview or args.torso_preview:
            parser.error("Incompatible QA suite or baseline")
        result=alternate(args.exe,args.output,light_preview=args.light_preview) if args.environment else alternate(args.exe,args.output)
    else:
        result=capture(args.exe,args.output,args.skin_preview,details=args.detail_shots,throws=args.throw_shots,
                       face_details=args.face_details,secondary=args.secondary_motion,socks=args.socks,
                       side_part=args.side_part,ground=args.ground_preview,torso_preview=args.torso_preview)
    print(json.dumps(result,ensure_ascii=False))
    if args.baseline:
        if args.environment:
            report=compare_views(args.baseline,args.output/"Saved",validate_environment(args.baseline),result)
        else:
            report=compare(args.baseline,args.output/"Saved",args.detail_shots,throws=args.throw_shots,
                           torso_preview=args.torso_preview)
        (args.output/"comparison.json").write_text(json.dumps(report,indent=2),encoding="utf8")

if __name__=="__main__":
    main()
