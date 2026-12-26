"""Build and verify a local Windows UE 5.9 game. No cloud rigging or visual approval."""
import argparse
from contextlib import contextmanager, nullcontext
import datetime
import hashlib
from itertools import product
import json
from pathlib import Path
import subprocess
import sys
import time

import AssetAudit
import GraphicsReview
import Release
import VisualQA
import WindowsBundle
from ReleaseEvidence import rows, integer, number, validate_replay

ROOT = Release.ROOT
SCANS = list(AssetAudit.DIMENSIONS)
PROFILES = list(AssetAudit.PROFILE_DIMENSIONS)
# 自動生成が確実なパスだけを列挙。個別の WardCast*_Head や手作り素材は対象外。
REAL = (SCANS + ["M_" + name for name in SCANS] + PROFILES +
        ["WardDNA", "M_Cornea_V2", "MisakiBob_V2", "Hair6_V2", "WardWear", "T_SkinMicroNormal",
         "T_Iris001_01_D", "T_EyeSclera_D"] +
        ["M_WardInstancedV1", "M_WardGlassV1", "M_WardDropletV2", "M_WardCurtainV1", "M_WardWearV1"] +
        [f"M_Neck{i}" for i in range(3)] + [f"M_WardCollarV2_{i}" for i in range(3)] +
        [f"Hair{i}_V2" for i in range(5)] +
        [f"M_Fibre{i}_V2" for i in range(6)] + AssetAudit.FACE_MATERIALS + AssetAudit.FALLBACK_MATERIALS)
GENERATORS = {"Surfaces.py", "Head.py", "Portrait.py", "Women.py", "Atmosphere.py", "WearTexture.py",
              "BakeFaces.py", "Expressions.py", "WardHair.inl", "WardHairProfile.h", "WardGroomBinding.h",
              "WardMode.cpp", "WardMode.h",
              "MorphBake.inl", "Build.cmd", "Ward.uproject"}
RESOLUTIONS = ((1280, 720), (1920, 1080))
QUALITIES = ("low", "medium", "high")


def generated_files(root):
    real = root / "Content/Real"
    data = root / "Content/WardData"
    outputs = {real / (name + ext) for name in REAL for ext in (".uasset", ".ubulk", ".uexp", ".uptnl")}
    outputs.update(data / name for name in ("Head.bin", "Bind.bin"))
    outputs.update(data / f"Corrections{i}.bin" for i in range(6))
    return outputs


def check_generated(root):
    required = [root / "Content/Real" / (name + ".uasset") for name in REAL]
    required.extend(root / "Content/WardData" / name for name in ("Head.bin", "Bind.bin"))
    for i in range(6):
        if (root / f"Content/Real/WardCast{i}_Head.uasset").is_file():
            required.append(root / f"Content/WardData/Corrections{i}.bin")
    for item in required:
        if not item.is_file() or not item.stat().st_size:
            raise RuntimeError(f"Generated asset missing or empty: {item}")


def fingerprints(root, baseline, engine, cache=None):
    """Hash inputs independently of outputs, including path changes and the selected UE build."""
    source, dependencies, generated = (hashlib.sha256() for _ in range(3))
    outputs = generated_files(root)
    cache = {} if cache is None else cache

    def add(path, *digests):
        stat = path.stat()
        key = (stat.st_size, stat.st_mtime_ns, stat.st_ctime_ns, stat.st_ino)
        if path not in cache or cache[path][0] != key:
            cache[path] = (key, Release.hash_file(path))
        for digest in digests:
            digest.update(f"{path}\0{cache[path][1]}\0".encode())

    if engine:
        add(engine / "Build/Build.version", source, dependencies)
    files = [root / "Ward.uproject", *root.glob("*.cmd")]
    for folder in ("Source", "Tools", "Config", "Art", "Content", "Plugins", "Shaders"):
        files.extend(p for p in (root / folder).rglob("*") if p.is_file() and
                     not set(p.relative_to(root).parts) & {"Binaries", "Intermediate", "Saved", "__pycache__", ".git"})
    for path in sorted(files):
        if path in outputs:
            add(path, generated)
        elif path.name in GENERATORS or path.relative_to(root).parts[0] in {"Art", "Content", "Plugins", "Config"}:
            add(path, source, dependencies)
        else:
            add(path, source)
    if baseline:
        source.update(str(baseline).encode())
        for suite, saved in GraphicsReview.baseline_dirs(baseline).items():
            for path in GraphicsReview.files(saved, suite):
                if path.is_file():
                    add(path, source)
    return source.hexdigest(), dependencies.hexdigest(), generated.hexdigest()


@contextmanager
def refresh_assets(root, backup):
    """Move existing generated assets aside, restoring them if the build fails."""
    candidates = generated_files(root)
    candidates.update(root / f"Saved/Expression{i}.bin" for i in range(-1, 6))
    moved = []
    new = {path for path in candidates if not path.exists()}
    try:
        for path in sorted(candidates - new):
            if path.is_file():
                target = backup / path.relative_to(root)
                target.parent.mkdir(parents=True, exist_ok=True)
                path.replace(target)
                moved.append((path, target))
        yield
    except BaseException:
        for path in new | {path for path, _ in moved}:
            if path.is_file():
                failed = backup / "failed" / path.relative_to(root)
                failed.parent.mkdir(parents=True, exist_ok=True)
                path.replace(failed)
        for path, target in reversed(moved):
            target.replace(path)
        raise


def write_json(path, value):
    temp = path.with_suffix(".tmp")
    temp.write_text(json.dumps(value, indent=2, ensure_ascii=False, allow_nan=False), encoding="utf-8")
    temp.replace(path)


def git_source(root):
    # 展開したソースが外側のGitリポジトリ内にあっても、そのコミットは記録しない。
    def git(*args):
        return subprocess.check_output(["git", "--no-optional-locks", *args], cwd=root,
                                       stderr=subprocess.DEVNULL, encoding="utf-8", timeout=10).strip()

    try:
        top, commit = git("rev-parse", "--show-toplevel", "HEAD").splitlines()
        if Path(top).resolve() != root.resolve():
            return None, None
    except (OSError, subprocess.SubprocessError, ValueError):
        return None, None

    try:
        dirty = bool(git("status", "--porcelain", "--untracked-files=normal"))
    except (OSError, subprocess.SubprocessError, ValueError):
        dirty = None
    return commit, dirty


def benchmark(stage):
    output = stage / "GraphicsBenchmark.csv"
    cmd = [sys.executable, ROOT / "Tools/Benchmark.py", stage / "Windows/Ward.exe",
           "--output", output, "--runs", "1", "--gpu-memory"]
    for w, h in RESOLUTIONS:
        cmd.extend(["--resolution", f"{w}x{h}"])
    for quality in QUALITIES:
        cmd.extend(["--quality", quality])
    Release.run("GraphicsBenchmark Windows", cmd, timeout=3600)
    expected = set(product(RESOLUTIONS, QUALITIES, (0, 1)))
    data = rows(output)
    for row in data:
        key = ((integer(row, "Width"), integer(row, "Height")), row["Quality"], integer(row, "Hair"))
        if key not in expected or integer(row, "Run") != 1 or integer(row, "Frames") != 240:
            raise ValueError(f"Unexpected benchmark: {key}")
        expected.remove(key)
        if any(number(row, field) <= 0 for field in ("MedianFrameMs", "MeanFPS", "Low1PctFPS")):
            raise ValueError(f"Invalid frame data: {key}")
        if row["MedianGPUMs"]:
            number(row, "MedianGPUMs")
    if expected:
        raise ValueError(f"Missing benchmarks: {expected}")
    memory = rows(stage / "GraphicsBenchmark-DeviceMemory.csv")
    return {"runs": len(data), "framesPerRun": 240, "csv": output.name,
            "deviceMemoryCsv": "GraphicsBenchmark-DeviceMemory.csv",
            "deviceWideSamplesAvailable": any(r["Status"] == "sampled" for r in memory)}


def verify_once(root, baseline=None):
    folder = root / "Saved/Graphics59"
    destination = folder / datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    destination.mkdir(parents=True)
    source_commit, source_dirty = git_source(root)
    report = {"run": destination.name, "visualReviewRequired": True, "cloud": False,
              "baseline": str(baseline) if baseline else None, "state": "running",
              "sourceCommit": source_commit, "sourceWorkingTreeDirty": source_dirty}

    def record(phase, **values):
        report.update(phase=phase, updated=datetime.datetime.now(datetime.timezone.utc).isoformat(), **values)
        write_json(destination / "report.json", report)
        write_json(folder / "last.json", report)
        print(f'[{report["state"]}] {phase}', flush=True)

    try:
        record("preflight")
        if sys.platform != "win32":
            raise RuntimeError("Windows + UE 5.9 is required for actual graphics verification")
        engine = Release.find_engine()
        version = Release.read_engine_version(engine)
        if version[:2] != (5, 9):
            raise RuntimeError("UE 5.9 is required")
        for name in SCANS + PROFILES:
            if not (root / "Art" / (name + ".png")).is_file():
                raise RuntimeError(f"Missing source image Art/{name}.png")
        report["assets"]=Release.preflight(False)
        if baseline:
            VisualQA.validate(baseline, baseline=True)
        before, deps, outputs = fingerprints(root, baseline, engine)
        stamp = folder / "assets.json"
        try:
            previous = json.loads(stamp.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            previous = None
        refresh = previous != {"dependencies": deps, "outputs": outputs}
        record("build_editor", sourceSHA256=before, engine=".".join(map(str, version)),
               refreshGeneratedAssets=refresh)
        args = argparse.Namespace(local=True, cloud=False, verify_cloud=False, rebuild_cast=False,
                                  steam=False, test_local=False, compare_rhi=False, test_bundle=True)

        def on_stage(stage):
            # 生成できていない素材を含めて配布版を作らない。
            check_generated(root)
            after, current_deps, generated = fingerprints(root, baseline, engine)
            if before != after or deps != current_deps:
                raise RuntimeError("Inputs changed during build. Rebuild required.")
            record("package_and_capture", stage=str(stage), generatedSHA256=generated)

        with refresh_assets(root, destination / "backup") if refresh else nullcontext():
            stage = Release.release(args, on_stage=on_stage)
            generated = report["generatedSHA256"]
            if fingerprints(root, baseline, engine) != (before, deps, generated):
                raise RuntimeError("Inputs changed during packaging. Rebuild required.")
            write_json(stamp, {"dependencies": deps, "outputs": generated})
        record("validate_runtime")
        validate_replay(stage/"Test/Saved/ReplayTrace.txt")
        report["renderer"]=AssetAudit.render_info(stage / "Test/Saved/GraphicsCVars.csv")
        counts = {}
        for name, expected in {"VisualQA": len(VisualQA.expected()), "EnvironmentQA": 28, "PoseQA": 90,
                               "FacilityQA": 16, "HandQA": 36, "Test": len(Release.GAMEPLAY_SHOTS)}.items():
            manifest = json.loads((stage / name / "manifest.json").read_text(encoding="utf-8"))
            if (manifest["count"] != expected or len(manifest["screenshots"]) != expected
                    or manifest["captureValidated"] is not True):
                raise RuntimeError(f"Incomplete capture: {name}")
            counts[name] = manifest["count"]
        # 長時間の試合・性能測定を待たずに今回の原寸画像を確認できるようにする。
        record("export_frames", screenshots=counts)
        review_archive = GraphicsReview.export_frames(stage, destination, report)
        report["reviewArchive"] = str(review_archive)
        print(f"Review frames: {review_archive}", flush=True)
        if baseline:
            record("compare_screenshots", screenshots=counts)
            comparison = VisualQA.compare(baseline, stage / "VisualQA/Saved")
            write_json(stage / "comparison.json", comparison)
            report["comparison"] = "comparison.json"
        record("series_matrix_and_groom", screenshots=counts)
        _, summary = Release.release_suite(stage)
        matrix_matches = sum(group["matches"] for group in summary.values())
        if matrix_matches != 90:
            raise ValueError("Incomplete matrix simulation")
        record("benchmark_quality_and_resolution", seriesMatches=90, matrixMatches=matrix_matches, matrix=summary)
        result = benchmark(stage)
        record("review_index", benchmark=result)
        page = GraphicsReview.generate(stage, baseline)
        def verify_inputs():
            if fingerprints(root, baseline, engine) != (before, deps, generated):
                raise RuntimeError("Inputs changed during verification. Rebuild required.")
            if source_commit is not None and git_source(root)[0] != source_commit:
                raise RuntimeError("Git HEAD changed during verification. Rebuild required.")

        verify_inputs()
        record("archive_test_build", reviewPage=page.name)
        package = WindowsBundle.publish(root, stage, report, verify_inputs)
        record("complete", state="passed_pending_visual_review", **package)
        Release.status(f"Windows test build: {package['archive']} / Visual review: {page}")
    except (Exception, KeyboardInterrupt) as error:
        record(report["phase"], state="failed", error={"type": type(error).__name__, "message": str(error)})
        print(f"{type(error).__name__}: {error}", file=sys.stderr)
        if isinstance(error, KeyboardInterrupt):
            raise
    return report


def watch(root, baseline, run):
    # 毎回別プロセスで実行し、Python 検証コードの変更も次の回に反映する。
    cache = {}

    def read():
        try:
            try:
                engine = Release.find_engine()
            except RuntimeError:
                engine = None
            return fingerprints(root, baseline, engine, cache)
        except (OSError, ValueError) as error:
            return (str(error), None, None)

    while True:
        before = read()
        run()
        # ビルド自身の生成物更新は変更トリガーにしない。失敗しても同じ入力で回さない。
        observed = (*before[:2], read()[2])
        print("Waiting for input changes (Ctrl+C to stop)...", flush=True)
        while read() == observed:
            time.sleep(5)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--watch", action="store_true", help="Wait for changes after each pass or failure")
    parser.add_argument("--baseline", type=Path, help="Previous stage directory or its VisualQA/Saved folder")
    args = parser.parse_args(argv)
    baseline = args.baseline.resolve() if args.baseline else None
    if baseline and baseline.name.lower() != "saved":
        baseline = baseline / ("Saved" if baseline.name.lower() == "visualqa" else "VisualQA/Saved")
    if args.watch and sys.platform == "win32":
        cmd = [sys.executable, "-B", "-u", str(Path(__file__).resolve())]
        if baseline:
            cmd.extend(["--baseline", str(baseline)])
        with Release.build_lock(Release.LOGS / "graphics-watch.lock"):
            watch(ROOT, baseline, lambda: subprocess.run(cmd, cwd=ROOT))
    with Release.build_lock(Release.LOGS / "build.lock"):
        report = verify_once(ROOT, baseline)
    return 0 if report["state"] == "passed_pending_visual_review" else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
