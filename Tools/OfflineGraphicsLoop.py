"""Run the offline checks once or watch for source changes with --watch.

Each iteration has a separate report. Skipped tests and interrupted runs are
incomplete. No offline result grants UE build or visual approval.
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
from time import sleep

ROOT=Path(__file__).resolve().parents[1]
LOG=ROOT/"Saved/GraphicsOffline"
TESTS=("TestGraphics.py","TestVisualQA.py","TestRelease.py","TestFaceTrack.py",
       "TestOfflineLoop.py","TestMaterials.py","TestScanAudit.py",
       "TestApparelScans.py","TestInterior.py","TestRendering.py","TestBindAudit.py","TestFaceLandmarks.py",
       "TestExpressions.py","TestBodyProportions.py","TestBenchmark.py","TestAnatomy.py",
       "TestWomen.py","TestPortraitProjection.py")
STATES=("SOURCE","BASE","WAIT","OPEN","DONE")
COUNTS=("ran","passed","skipped","failures","errors","expected_failures","unexpected_successes")

def source_paths(root):
    for folder in ("Source","Tools","Config"):
        for path in sorted((root/folder).rglob("*")):
            if path.is_file() and path.suffix in (".cpp",".h",".inl",".py",".ini",".cs",".cmd",".cjs"):
                yield path
    for scan in sorted((root/"Art").glob("Scan[0-689].png")):
        if scan.is_file():yield scan
    for name in ("WardWomenV1.png","WardMenV1.png","WardMenV2.png"):
        path=root/"Art"/name
        if path.is_file():yield path
    # QAビルド中に自動生成される派生物は除外。原本と人物別DNAの差し替えには追従する。
    for name in ["M_Ward.uasset"]+[f"Real/WardCast{i}_Head.uasset" for i in range(6)]:
        path=root/"Content"/name
        if path.is_file():yield path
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

def unittest_counts(log):
    """Count unittest's final summary. A test that never finished has no pass count."""
    summaries=re.findall(r"^Ran (\d+) tests? in [^\n]+",log,re.M)
    endings=re.findall(r"^(OK|FAILED)(?: \(([^)]*)\))?\s*$",log,re.M)
    if len(summaries)!=1 or len(endings)!=1:
        raise ValueError("Missing or ambiguous unittest summary")
    outcome,details=endings[0]
    counts=dict.fromkeys(COUNTS,0)
    counts["ran"]=int(summaries[0])
    if details:
        for field in details.split(", "):
            name,separator,number=field.partition("=")
            key=name.replace(" ","_")
            if not separator or key not in COUNTS[2:] or not number.isdigit():
                raise ValueError("Unrecognized unittest summary field")
            counts[key]=int(number)
    # setUpClass failures and failing subtests do not always contribute to testsRun.
    # Do not infer a successful-test count from an unsuccessful suite.
    counts["passed"]=None if outcome=="FAILED" else max(0,counts["ran"]-sum(counts[k] for k in COUNTS[2:]))
    return counts

def run_suite(name,out):
    started=time.monotonic()
    path=out/(name+".log")
    entry=dict(test=name,returncode=None,counts=None,complete=False)
    try:
        with path.open("wb") as stream:
            result=subprocess.run([sys.executable,"-B",str(ROOT/"Tools"/name),"-v"],cwd=ROOT,stdout=stream,
                                  stderr=subprocess.STDOUT,timeout=180)
        entry["returncode"]=result.returncode
        counts=unittest_counts(path.read_text(encoding="utf8",errors="replace"))
        entry["counts"]=counts
        entry["complete"]=result.returncode==0 and counts["ran"]>0 and counts["ran"]==counts["passed"]
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        entry["error"]=f"{type(error).__name__}: {error}"
    entry["seconds"]=round(time.monotonic()-started,3)
    return entry

def run_once():
    LOG.mkdir(parents=True,exist_ok=True)
    stamp=datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    out=LOG/stamp
    out.mkdir()
    before=after=None
    tasks=dict.fromkeys(STATES,None)
    results=[]
    diagnostics=[]
    try:
        before=fingerprint(ROOT)
        tasks=ledger(ROOT)
        for path in (ROOT/"Tools").glob("*.py"):
            ast.parse(path.read_text(encoding="utf-8-sig"),filename=str(path))
        results=[run_suite(name,out) for name in TESTS]
        after=fingerprint(ROOT)
    except (OSError,SyntaxError,ValueError,RuntimeError) as error:
        # 保存途中の不完全なファイルも失敗として記録し、監視は次の変更を待つ。
        diagnostics.append(f"{type(error).__name__}: {error}")
    stable=before is not None and before==after
    counts={key:sum(item["counts"][key] or 0 for item in results if item["counts"] is not None)
            for key in COUNTS}
    counts["incomplete_suites"]=len(TESTS)-sum(item["complete"] for item in results)
    counts["unreported_suites"]=len(TESTS)-sum(item["counts"] is not None for item in results)
    if counts["unreported_suites"] or any(x["counts"]["passed"] is None for x in results):
        counts["passed"]=None
    report=dict(timestamp=stamp,source_sha256=before,stable_source=stable,tasks=tasks,tests=results,
                test_counts=counts,diagnostics=diagnostics,
                passed=stable and bool(results) and not counts["incomplete_suites"] and not diagnostics,
                ue_build_verified=False,visual_review_verified=False)
    result=json.dumps(report,indent=2,ensure_ascii=False)
    (out/"report.json").write_text(result,encoding="utf8")
    temp=out/"last.tmp"
    temp.write_text(result,encoding="utf8")
    temp.replace(LOG/"last.json")
    print(result,flush=True)
    return report

def wait_for_edit(previous):
    while True:
        try:
            if fingerprint(ROOT)!=previous:return
        except OSError:
            # エディタが一時ファイルを置換している間は短時間待って再確認する。
            pass
        sleep(2)

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--watch",action="store_true")
    args=p.parse_args()
    while True:
        report=run_once()
        if not args.watch or (report["passed"] and report["tasks"]["DONE"]==200):
            return 0 if report["passed"] else 1
        wait_for_edit(report["source_sha256"])

if __name__=="__main__":sys.exit(main())
