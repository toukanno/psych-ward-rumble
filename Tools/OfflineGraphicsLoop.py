"""Repeat real offline checks after changes; never convert a static result to visual approval.

Run once per edit batch by default. --watch monitors the repository for further edits,
re-runs checks only when source changes, and records every iteration.
This does not invent source changes or synthesize game screenshots.
"""
import argparse
import ast
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
LOG=ROOT/"Saved/GraphicsOffline"
TESTS=("TestGraphics.py","TestVisualQA.py","TestRelease.py","TestFaceTrack.py")

def source_paths(root):
    for folder in ("Source","Tools","Config"):
        for path in sorted((root/folder).rglob("*")):
            if path.is_file() and path.suffix in (".cpp",".h",".inl",".py",".ini",".cs",".cmd",".cjs"):
                yield path
    for name in ("Build.cmd","Play.cmd","Package.cmd","Ward.uproject","GRAPHICS_TASKS.md"):
        yield root/name

def fingerprint(root):
    sha=hashlib.sha256()
    for path in source_paths(root):
        sha.update(str(path.relative_to(root)).encode())
        sha.update(b"\0")
        sha.update(path.read_bytes())
        sha.update(b"\0")
    return sha.hexdigest()

def ledger(root):
    lines=(root/"GRAPHICS_TASKS.md").read_text(encoding="utf8").splitlines()
    parsed={}
    for line in lines:
        match=re.match(r"^\|\s*(\d{3})\s*\|[^|]*\|\s*(SOURCE|BASE|WAIT|OPEN|DONE)\s*\|([^|]+)\|",line)
        if not match:continue
        n=int(match[1])
        if n in parsed:raise RuntimeError(f"Duplicate graphics task {n:03d}")
        parsed[n]=(match[2],match[3].strip())
    if set(parsed)!=set(range(1,201)):raise RuntimeError("Graphics ledger must contain all 200 unique tasks")
    # A DONE row is only permitted with a concrete evidence path, not a static status alone.
    for n,(state,note) in parsed.items():
        if state=="DONE" and not re.search(r"(?:Saved/|Dist/|https://).+",note):
            raise RuntimeError(f"Task {n:03d} lacks visual evidence")
    return {state:sum(row[0]==state for row in parsed.values()) for state in ("SOURCE","BASE","WAIT","OPEN","DONE")}

def run_once():
    LOG.mkdir(parents=True,exist_ok=True)
    stamp=datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    out=LOG/stamp
    out.mkdir()
    tasks=ledger(ROOT)
    for path in (ROOT/"Tools").glob("*.py"):
        ast.parse(path.read_text(encoding="utf8"),filename=str(path))
    before=fingerprint(ROOT)
    results=[]
    for name in TESTS:
        started=time.monotonic()
        with (out/(name+".log")).open("wb") as stream:
            result=subprocess.run([sys.executable,"-B",str(ROOT/"Tools"/name)],cwd=ROOT,stdout=stream,
                                  stderr=subprocess.STDOUT,timeout=180)
        results.append(dict(test=name,returncode=result.returncode,seconds=round(time.monotonic()-started,3)))
    after=fingerprint(ROOT)
    report=dict(timestamp=stamp,source_sha256=before,stable_source=before==after,tasks=tasks,tests=results,
                passed=before==after and all(x["returncode"]==0 for x in results),
                ue_build_verified=False,visual_review_verified=False)
    result=json.dumps(report,indent=2,ensure_ascii=False)
    (out/"report.json").write_text(result,encoding="utf8")
    temp=LOG/"last.tmp"
    temp.write_text(result,encoding="utf8")
    temp.replace(LOG/"last.json")
    print(result,flush=True)
    return report

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--watch",action="store_true")
    args=p.parse_args()
    while True:
        report=run_once()
        if not args.watch or report["tasks"]["DONE"]==200:
            return 0 if report["passed"] else 1
        previous=report["source_sha256"]
        while fingerprint(ROOT)==previous:
            time.sleep(2)

if __name__=="__main__":sys.exit(main())
