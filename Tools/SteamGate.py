"""Local SteamPipe staging and release-evidence checks. Never logs in, uploads or publishes."""
import argparse
import csv
import datetime
import hashlib
import json
import re
import shutil
import stat
import tempfile
from pathlib import Path, PurePosixPath
from zipfile import ZipFile
from PIL import Image
from ReleaseEvidence import GAMEPLAY_SHOTS,validate_series,validate_matrix,validate_replay,validate_groom1080

MANUAL={
    "clean_install":"Clean Windows install, no Python or editor; offline launch, three roles, 5+ minutes, exit",
    "gamepad":"Physical gamepad: title, settings, pause, movement, camera, fire, ability, same-seed replay, exit",
    "keyboard":"Keyboard/mouse: remap, reset, pause, resume, result, exit, old and corrupt preferences",
    "hud":"720p, 1080p, 1440p, ultrawide and largest text; inspect Japanese labels, menus and health indicators",
    "stages":"Both stages, six doorways, camera, walls, respawns, idle CPU and all presets",
    "characters":"Six distinct MetaHuman characters, DNA/Groom, LOD, skin and motion; new character not advertised unless shipped",
    "balance":"Review the 180-match results, difficulty differences and spawn repeat KO; record accepted balance thresholds",
    "performance":"Record actual minimum target CPU/GPU/driver/RAM, frame rates and stability on that machine",
    "camera_privacy":"Steam depot without face tool: no camera permission, no download, no tracking on normal launch",
    "asset_rights":"Review AssetInventory.csv, file-level provenance/licenses, attribution notices, and bundled assets",
    "store_content":"Store screenshots and description reflect final game; content questionnaire, age disclosures and localization",
    "steam_install":"Configure Win64 depot, launch Ward.exe, package, redistributables; privately upload and test install/update",
}
BASE_EVIDENCE={"Cases.txt","ReplayTrace.txt","Series.csv","Matrix.csv","Groom1080.csv","AssetInventory.csv"}|{f"RigTest{i}.txt" for i in range(6)}|{f"Screenshots/{name}.png" for name in GAMEPLAY_SHOTS}|{f"Logs/{name}.log" for name in ("Build","Package","Test","Series","Matrix","Benchmark")}
BASE_EVIDENCE.update({"Runtime.txt","NeckRim.csv","ExpressionDelta.csv","VisualQA/Saved/VisualSeam.csv"})
for suite in ("VisualQA","EnvironmentQA","PoseQA","FacilityQA","HandQA"):
    BASE_EVIDENCE.update({f"{suite}/manifest.json",f"{suite}/Saved/{suite}Complete.txt"})
OMIT_FILES={"FaceTrack.py","FaceCapture.cmd","steam_appid.txt"}
SHA=re.compile(r"[0-9a-f]{64}\Z")
REV=re.compile(r"[0-9a-f]{40}\Z")

def digest(path):
    value=hashlib.sha256()
    with Path(path).open("rb") as handle:
        for part in iter(lambda:handle.read(1024*1024),b""):value.update(part)
    return value.hexdigest()

def safe_relative(name):
    path=PurePosixPath(name)
    if not name or "\\" in name or name.startswith("/") or any(
        part in ("",".","..") or ":" in part or part.endswith((" ",".")) or
        re.fullmatch(r"(?i)(con|prn|aux|nul|com[1-9]|lpt[1-9])",part.split(".")[0])
        for part in name.split("/")):
        raise ValueError(f"Unsafe path: {name}")
    return path

def read_json(path):
    data=json.loads(Path(path).read_text(encoding="utf-8-sig"))
    if not isinstance(data,dict):raise ValueError("Expected JSON object")
    return data

def validate_inventory(path):
    known=set()
    with Path(path).open(encoding="utf-8-sig",newline="") as handle:
        for row in csv.DictReader(handle):
            name=str(safe_relative(row["Path"]))
            if name.casefold() in known or int(row["Size"])<=0 or not SHA.fullmatch(row["SHA256"]):
                raise ValueError("Invalid asset inventory")
            known.add(name.casefold())
    for i in range(6):
        if f"content/real/wardcast{i}_head.uasset" not in known:raise ValueError("Missing individual DNA in inventory")

def validate_candidate(report):
    from Release import REQUIRED,check_view,check_neck_motion
    from VisualQA import validate,validate_environment,validate_pose,validate_facility,validate_hand
    report=Path(report).resolve()
    data=read_json(report)
    if (data.get("schema")!=2 or data.get("candidateType")!="steam-automated" or
        data.get("cloudRequired") is not True or not re.fullmatch(r"5\.9\.\d+",str(data.get("engineVersion"))) or
        not REV.fullmatch(str(data.get("sourceCommit"))) or data.get("seriesRuns")!=90 or data.get("matrixRuns")!=90):
        raise ValueError("Not a strict UE 5.9 Windows release candidate")
    name=data.get("archive")
    if not isinstance(name,str) or len(safe_relative(name).parts)!=1 or not name.endswith(".zip"):
        raise ValueError("Bad archive name")
    archive=report.parent/name
    if not SHA.fullmatch(str(data.get("sha256"))) or digest(archive)!=data["sha256"]:
        raise ValueError("Archive hash mismatch")
    files=data.get("evidence")
    if not isinstance(files,dict) or not BASE_EVIDENCE<=files.keys():
        raise ValueError("Required evidence missing")
    root=report.parent/"Evidence"
    for name,value in files.items():
        f=root/safe_relative(name)
        if not SHA.fullmatch(str(value)) or digest(f)!=value:raise ValueError(f"Evidence hash mismatch: {name}")
        if name in ("Logs/Build.log","Logs/Package.log","Logs/Benchmark.log") and f.stat().st_size==0:raise ValueError(f"Empty build or test log: {name}")
    runtime=(root/"Runtime.txt").read_text(encoding="utf-8-sig").strip()
    if runtime.lower()!=data["engineVersion"]+" d3d11" or data.get("visualReviewRequired") is not True:
        raise ValueError("Runtime mismatch or missing visual review flag")
    check_neck_motion(root,True)
    # 再検証時も全画面と、ビルドが生成したマニフェストの一致を要求する。
    for suite,validator in (("VisualQA",validate),("EnvironmentQA",validate_environment),("PoseQA",validate_pose),
                            ("FacilityQA",validate_facility),("HandQA",validate_hand)):
        manifest=read_json(root/suite/"manifest.json")
        actual=validator(root/suite/"Saved")
        for report in (manifest,actual):
            for entry in report["screenshots"]:
                entry["file"]=entry["file"].replace(chr(92),"/")
        if manifest!=actual:
            raise ValueError(f"{suite} manifest mismatch")
        for entry in actual["screenshots"]:
            if files.get(suite+"/Saved/"+entry["file"])!=entry["sha256"]:
                raise ValueError(f"Missing screenshot evidence for {suite}")
    cases={}
    for line in (root/"Cases.txt").read_text(encoding="utf-8-sig").splitlines():
        key,value=line.split("=",1)
        if key in cases:raise ValueError("Duplicate game assertion")
        cases[key]=value
    if not REQUIRED<=cases.keys() or any(value!="1" for value in cases.values()):raise ValueError("Game assertions failed")
    validate_replay(root/"ReplayTrace.txt")
    validate_inventory(root/"AssetInventory.csv")
    if len(data.get("rigs",[]))!=6:raise ValueError("Rig evidence missing")
    for i in range(6):
        stats=dict(pair.split("=",1) for pair in (root/f"RigTest{i}.txt").read_text(encoding="utf-8-sig").split())
        if (int(stats["Style"])!=i or stats["Individual"]!="1" or int(stats["Mapped"])<1 or
            int(stats["Controls"])<21 or int(stats["Shapes"])<1 or not 0<float(stats["MorphCm"])<10 or
            not 0<float(stats["PeakCm"])<1000):raise ValueError(f"Invalid rig {i}")
        if stats!=data["rigs"][i]:raise ValueError(f"Rig report differs for {i}")
    # 画面一覧から抜けやすい設定・操作キー・カーテンも、実画像として読めることを要求する。
    for shot in GAMEPLAY_SHOTS:
        path=root/f"Screenshots/{shot}.png"
        if shot in ("Ward1","Ward3","Ward6","Ward19","Ward42"):
            check_view(path)
        else:
            with Image.open(path) as image:
                if image.format!="PNG" or image.width<320 or image.height<180:
                    raise ValueError(f"Bad screenshot {shot}")
                image.load()
    validate_series(root/"Series.csv")
    if validate_matrix(root/"Matrix.csv")!=data.get("matrixSummary"):raise ValueError("Matrix summary mismatch")
    validate_groom1080(root/"Groom1080.csv")
    # Integrity and basic launchable payload; this does not replace a clean installation test.
    with ZipFile(archive) as z:
        names=checked_entries(z)
        expected={"Ward.exe","Ward/Binaries/Win64/Ward-Win64-Shipping.exe"}
        if not expected<=names.keys():raise ValueError("Missing Windows executables")
        for name in expected:
            with z.open(names[name]) as handle:
                if handle.read(2)!=b"MZ":raise ValueError(f"Invalid executable: {name}")
        paks={PurePosixPath(n).suffix for n,info in names.items() if n.startswith("Ward/Content/Paks/") and info.file_size>0}
        if ".pak" not in paks and not {".utoc",".ucas"}<=paks:raise ValueError("Cooked content missing")
        if z.testzip() is not None:raise ValueError("ZIP CRC failure")
    return data,archive

def checked_entries(z):
    entries={};seen=set()
    for item in z.infolist():
        if item.is_dir():
            safe_relative(item.filename.rstrip("/"));continue
        path=safe_relative(item.filename)
        if len(path.parts)<2 or path.parts[0]!="Windows" or stat.S_ISLNK(item.external_attr>>16):
            raise ValueError("Unexpected ZIP layout or symlink")
        relative=PurePosixPath(*path.parts[1:]).as_posix()
        if relative.casefold() in seen:raise ValueError("Duplicate Windows file path")
        seen.add(relative.casefold());entries[relative]=item
    return entries

def make_manual_template(report,destination):
    data=read_json(report)
    template={"archiveSHA256":data["sha256"],"sourceCommit":data["sourceCommit"],"tester":"","machine":"",
        "checks":{key:{"description":value,"status":"pending","evidence":""} for key,value in MANUAL.items()}}
    with Path(destination).open("x",encoding="utf-8") as f:json.dump(template,f,ensure_ascii=False,indent=2)

def validate_manual(data,path):
    manual=read_json(path)
    if manual.get("archiveSHA256")!=data["sha256"] or manual.get("sourceCommit")!=data["sourceCommit"]:
        raise ValueError("Manual evidence targets another build")
    if not all(isinstance(manual.get(k),str) and manual[k].strip() for k in ("tester","machine")):
        raise ValueError("Tester and machine are required")
    checks=manual.get("checks")
    if not isinstance(checks,dict):raise ValueError("Manual checks missing")
    pending=[]
    for key in MANUAL:
        item=checks.get(key)
        if not isinstance(item,dict) or item.get("status")!="pass" or not isinstance(item.get("evidence"),str) or not item["evidence"].strip():pending.append(key)
    if pending:raise ValueError("Manual checks pending: "+", ".join(pending))

def steam_id(value):
    if not re.fullmatch(r"[1-9][0-9]{0,9}",str(value)) or int(value)>4294967295:
        raise ValueError("Real numeric Steam AppID/DepotID required")
    return str(value)

def write_script(path,app,depot,revision,preview):
    path.write_text(f''' "AppBuild"
{{
    "AppID" "{app}"
    "Desc" "WARD 03 UE5.9 {revision[:12]}"
    "ContentRoot" "content"
    "BuildOutput" "output"
    "Preview" "{int(preview)}"
    "Depots"
    {{
        "{depot}"
        {{
            "FileMapping"
            {{
                "LocalPath" "*"
                "DepotPath" "."
                "recursive" "1"
            }}
        }}
    }}
}}
'''.lstrip(),encoding="utf-8")

def stage(report,output,app,depot,allow_private_config=False):
    app,depot=steam_id(app),steam_id(depot)
    data,archive=validate_candidate(report)
    output=Path(output).resolve()
    if output.exists():raise FileExistsError("Choose a new staging folder")
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="WardSteam-",dir=output.parent) as tmp:
        root=Path(tmp)/"stage";content=root/"content";content.mkdir(parents=True)
        manifest={}
        with ZipFile(archive) as z:
            for name,item in checked_entries(z).items():
                rel=PurePosixPath(name)
                if rel.name.casefold() in {n.casefold() for n in OMIT_FILES} or rel.suffix.lower() in (".pdb",".dmp",".log") or any(part=="saved" for part in map(str.lower,rel.parts)):
                    continue
                target=content/rel;target.parent.mkdir(parents=True,exist_ok=True)
                with z.open(item) as src,target.open("xb") as dst:shutil.copyfileobj(src,dst)
                manifest[name]=digest(target)
        write_script(root/"preview.vdf",app,depot,data["sourceCommit"],True)
        if allow_private_config:write_script(root/"private-upload.vdf",app,depot,data["sourceCommit"],False)
        (root/"Manifest.json").write_text(json.dumps({"sourceCommit":data["sourceCommit"],
            "archiveSHA256":data["sha256"],"appID":app,"depotID":depot,"files":manifest,
            "manualStatus":"pending; no upload or publication performed"},indent=2),encoding="utf-8")
        root.rename(output)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    sub=p.add_subparsers(dest="action",required=True)
    v=sub.add_parser("verify");v.add_argument("report",type=Path)
    s=sub.add_parser("stage");s.add_argument("report",type=Path);s.add_argument("output",type=Path)
    s.add_argument("--app-id",required=True);s.add_argument("--depot-id",required=True)
    s.add_argument("--private-upload-config",action="store_true",help="generate upload VDF only; no upload or automatic live branch")
    m=sub.add_parser("manual");m.add_argument("report",type=Path);m.add_argument("manual",type=Path)
    args=p.parse_args()
    try:
        if args.action=="stage":
            stage(args.report,args.output,args.app_id,args.depot_id,args.private_upload_config)
            print("Local SteamPipe staging complete. No upload or publication.")
        else:
            data,_=validate_candidate(args.report)
            if args.action=="manual":
                validate_manual(data,args.manual)
                print("Automated evidence + manual attestations recorded. Steam review/approval not implied.")
            else:
                print("Automated evidence verified. Manual Steam checks remain.")
    except (OSError,ValueError,KeyError,TypeError,RuntimeError) as error:
        p.exit(1,str(error)+"\n")
if __name__=="__main__":main()
