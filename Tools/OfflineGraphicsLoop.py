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
import os
import shutil
import tempfile
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
LOG=ROOT/"Saved/GraphicsOffline"

STATES=("SOURCE","BASE","WAIT","OPEN","DONE")
# この2つはゲームのコードを抽出してから対応するPythonテスト内でコンパイルする。
EXTRACTED={"TestAnatomy.cpp":"TestAnatomy.py","TestFallbackProjection.cpp":"TestFallbackProjection.py"}

def source_paths(root):
    for folder in ("Source","Tools","Config",".github/workflows"):
        for path in sorted((root/folder).rglob("*")):
            if path.is_file() and path.suffix in (".cpp",".h",".inl",".py",".ini",".cs",".cmd",".cjs",".yml"):
                yield path
    for pattern in ("*.cmd","*.uproject","*.md"):
        yield from sorted(root.glob(pattern))

def fingerprint(root):
    sha=hashlib.sha256()
    # 原画の差し替えも再検査対象。ソース本文を読む各検査にはPNGを渡さない。
    from itertools import chain
    for path in chain(source_paths(root), sorted((root/"Art").glob("*.png"))):
        sha.update(str(path.relative_to(root)).encode())
        sha.update(b"\0")
        sha.update(path.read_bytes())
        sha.update(b"\0")
    return sha.hexdigest()

def ledger(root):
    lines=(root/"GRAPHICS_TASKS.md").read_text(encoding="utf-8-sig").splitlines()
    parsed={}
    for line in lines:
        if not re.match(r"^\|\s*\d+\s*\|",line):continue
        match=re.fullmatch(r"\|\s*(\d{3})\s*\|([^|]+)\|\s*(SOURCE|BASE|WAIT|OPEN|DONE)\s*\|([^|]+)\|\s*",line)
        if not match or not match[2].strip() or not match[4].strip():
            raise RuntimeError(f"Malformed graphics task row: {line[:100]}")
        n=int(match[1])
        if n in parsed:raise RuntimeError(f"Duplicate graphics task {n:03d}")
        parsed[n]=(match[3],match[4].strip())
    if set(parsed)!=set(range(1,201)):raise RuntimeError("Graphics ledger must contain all 200 unique tasks")
    known={path.name for path in source_paths(root) if path.is_file()}
    for n,(state,note) in parsed.items():
        # 台帳で示した変更箇所が改名・削除されたままなら、検証完了と扱わない。
        if state in ("SOURCE","BASE"):
            files=re.findall(r"`([\w.-]+\.(?:cpp|inl|h|ini|cs|py|cmd|cjs|uproject))`",note)
            if not files:raise RuntimeError(f"Task {n:03d} has no source reference")
            missing=set(files)-known
            if missing:raise RuntimeError(f"Task {n:03d} refers to missing sources: {sorted(missing)}")
        if state=="DONE" and not re.search(r"(?:Saved/|Dist/|https://).+",note):
            raise RuntimeError(f"Task {n:03d} lacks visual evidence")
    counts={state:sum(row[0]==state for row in parsed.values()) for state in STATES}
    # 台帳本文から毎回再集計し、見出しの古い件数を通さない。
    headers=[line for line in lines if re.search(r"集計\s*[:：]",line)]
    if len(headers)!=1:
        raise RuntimeError("Expected exactly one graphics summary header")
    declared=re.findall(r"\b([A-Z]+)\s*=\s*(\d+)\b",headers[0])
    if len(declared)!=len(STATES) or {key:int(value) for key,value in declared}!=counts:
        raise RuntimeError(f"Graphics summary disagrees with task rows. Actual counts: {counts}")
    return counts

def run_once(require_native=False):
    LOG.mkdir(parents=True,exist_ok=True)
    stamp=datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    out=LOG/stamp
    out.mkdir()
    tasks=ledger(ROOT)
    for source,driver in EXTRACTED.items():
        if not all((ROOT/"Tools"/name).is_file() for name in (source,driver)):
            raise RuntimeError(f"Incomplete native test pair: {source}, {driver}")
    for path in (ROOT/"Tools").glob("*.py"):
        ast.parse(path.read_text(encoding="utf8"),filename=str(path))
    before=fingerprint(ROOT)
    results=[]
    compiler=next((shutil.which(k) for k in ("c++","g++","clang++","cl") if shutil.which(k)),None)
    missing=[]
    def execute(name,commands,work):
        started=time.monotonic()
        code=0
        with (out/(name+".log")).open("wb") as stream:
            for command in commands:
                try:
                    code=subprocess.run(command,cwd=work,stdout=stream,stderr=subprocess.STDOUT,
                                        env=dict(os.environ,PYTHONUTF8="1"),timeout=180).returncode
                except (OSError,subprocess.TimeoutExpired) as err:
                    stream.write(str(err).encode("utf8"))
                    code=124
                if code:
                    break
        if not code and name.endswith(".py"):
            output=(out/(name+".log")).read_text(encoding="utf8",errors="replace")
            # テスト収集漏れとスキップを合格扱いしない。
            if not re.search(r"(?m)^Ran [1-9]\d* tests? in ",output) or not re.search(r"(?m)^OK\s*$",output):
                code=1
        if code:
            print(name,(out/(name+".log")).read_text(encoding="utf8",errors="replace")[-2400:],flush=True)
        results.append(dict(test=name,returncode=code,seconds=round(time.monotonic()-started,3)))
    # UE に依存しない C++ と Python は、追加したテストも毎回自動で取り込む。
    for test in sorted((ROOT/"Tools").glob("Test*.py")):
        if test.name in ("TestBays.py","TestGameplay.py",*EXTRACTED.values()) and not compiler:
            missing.append(test.name)
            continue
        execute(test.name,[[sys.executable,"-B",str(test)]],ROOT)
    with tempfile.TemporaryDirectory() as td:
        for test in sorted((ROOT/"Tools").glob("Test*.cpp")):
            if test.name in EXTRACTED:
                continue
            if not compiler:
                missing.append(test.name)
                continue
            binary=Path(td)/(test.stem+(".exe" if os.name=="nt" else ""))
            if Path(compiler).stem.lower()=="cl":
                args=["/std:c++17","/EHsc","/utf-8",str(test),f"/Fe:{binary}"]
            else:
                args=["-std=c++17","-Wall","-Wextra","-Werror","-pedantic",str(test),"-o",str(binary)]
            execute(test.name,[[compiler,*args],[str(binary)]],td)
    after=fingerprint(ROOT)
    report=dict(timestamp=stamp,source_sha256=before,stable_source=before==after,tasks=tasks,tests=results,
                native_skipped=missing,
                passed=before==after and bool(results) and (not require_native or not missing) and all(x["returncode"]==0 for x in results),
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
    p.add_argument("--require-native",action="store_true")
    args=p.parse_args()
    while True:
        report=run_once(args.require_native)
        if not args.watch or (report["passed"] and report["tasks"]["DONE"]==200):
            return 0 if report["passed"] else 1
        previous=report["source_sha256"]
        while fingerprint(ROOT)==previous:
            time.sleep(2)

if __name__=="__main__":sys.exit(main())
