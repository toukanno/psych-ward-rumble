"""Unreal version-checked local release pipeline. Only --cloud can contact Epic for auto-rigging."""
import argparse
import csv
import datetime
import hashlib
import io
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import re
from contextlib import contextmanager
import zipfile
from PIL import Image,ImageStat
import AssetAudit

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / 'Dist'
DIST.mkdir(exist_ok=True)
from EnginePath import find_engine, read_engine_version
import shutil
from ReleaseEvidence import COMIC_SHOTS, GAMEPLAY_SHOTS, validate_groom1080, validate_matrix, validate_series
GAMEPLAY_SIZE = (1280, 720)
UE = None
REQUIRED=set('UniqueSlotRole0 UniqueSlotRole1 UniqueSlotRole2 Respawn ClearShot DoorBoundary KnockWin FrozenScore Restart Timeout Draw Passing DoubleKO ExcludeKO Pair OneWaiting SevenSeconds HiddenSafe Pause Restore Abort FinalFrame Cleanup Practice PracticeToNormal FrozenSimulation DisableActiveCall ReplayPhase KeySettingsRestore Elbows Knees ReplayTrace SweptContact SweptWall LoungeCollision RoundPresets KOBodyWall CameraHide CameraRecover CorrectiveDelta MatchLabel FinalRespawn FullTimeout FinalScoreRespawn SafeLane AimStable AimReplace AimShield ExcludePrivate AllyShot ShotDistance SlowClock BedCorners LockerCorners DoorGap WallSlide WindowLimit SeatLimit NeckRim FriendlyPush AimFade PillowRadius ThinWall WallImpact ImpactReset RoundTrips RoomTransfer BehindBed RetargetRoom'.split())
REQUIRED.update({
    "QuiltReflect", "QuiltSingle", "QuiltReturn", "QuiltDefaultCPU", "PatrolQuiet",
    "PatrolOverlap", "StampHit", "StampMiss", "CartSpill", "CartReset",
})
STATUS = DIST / 'ReleaseStatus59.txt'
LOGS = ROOT / 'Saved' / 'Release'
LOGS.mkdir(parents=True, exist_ok=True)
HEADS = [ROOT / 'Content' / 'Real' / f'WardCast{i}_Head.uasset' for i in range(6)]


def status(msg):
    # 英語版Windowsのリダイレクト先に日本語を出せない場合も、進捗ファイルには原文を残す。
    try:
        print(msg, flush=True)
    except UnicodeEncodeError:
        print(ascii(str(msg)), flush=True)
    temp = STATUS.with_suffix('.tmp')
    temp.write_text(f'{datetime.datetime.now():%Y-%m-%d %H:%M:%S}  {msg}\n', encoding='utf-8')
    temp.replace(STATUS)


def phase(label):
    key=label.split()[0]
    return {'Build':'エディタのビルド','AutoRig':'Epicの個別リグ作成','CheckCast':'6人の顔と補正形状の確認',
            'CheckNeck':'首の形状検査','Prepare':'表情の準備','Resample':'表情の再サンプリング',
            'Package':'Windows配布版のビルド','Test-default':'標準の起動テスト',
            'Test-d3d11':'DirectX 11の起動テスト','Test-d3d12':'DirectX 12の起動テスト'}.get(key,label)


def failure_reason(label, log):
    if label.startswith('AutoRig'):
        message=log.read_text(encoding='utf8',errors='replace').lower()
        if any(code in message for code in ('invalid_grant','token expired','expired token','invalid_token',
                                            'http 401','status code: 401','errors.com.epicgames.account.invalid_token')):
            return 'Epicの認証が無効です。再ログイン後に再開してください。'
        return '個別リグの生成または保存に失敗しました。'
    return phase(label)+'に失敗しました。'


def run(label, cmd, env=None, timeout=3600):
    status(phase(label))
    log = LOGS / (label.split()[0] + '.log')
    with log.open('wb') as output:
        result = subprocess.run(cmd, cwd=ROOT, env={**os.environ, **(env or {})},
                                stdout=output, stderr=subprocess.STDOUT, timeout=timeout)
    if result.returncode:
        raise RuntimeError(f'{failure_reason(label,log)} 終了コード {result.returncode}。記録先 {log}')


def check_heads():
    missing = [h.name for h in HEADS if not h.is_file() or not h.stat().st_size]
    if missing:
        raise RuntimeError('Missing character DNA: ' + ', '.join(missing))
    if len({hashlib.sha256(h.read_bytes()).digest() for h in HEADS}) != 6:
        raise RuntimeError('Duplicate character DNA files')
    for index,asset in enumerate(HEADS):
        with asset.open('rb') as f:
            header=f.read(65536)
        ids=set(re.findall(rb'WardCast([0-9]+)_Head', header))
        if ids!={str(index).encode('ascii')}:
            raise RuntimeError(f'個別DNAの人物番号が不一致です。対象 {asset.name}、期待値 {index}')


def check_camera_detail(image, name):
    # スコアと操作バーを除き、画面中央の複数箇所に背景の細部が見えるか調べる。
    w, h = image.size
    gray = image.convert('L').crop((0, h // 5, w, 4 * h // 5)).resize((160, 90))
    textured = sum(ImageStat.Stat(gray.crop((x, y, x + 20, y + 15))).stddev[0] > 6
                   for y in range(0, 90, 15) for x in range(0, 160, 20))
    if textured < 9:
        raise RuntimeError(f'Obstructed camera {name}: {textured} detailed tiles')

def require_fresh(user):
    if (user/'Saved').exists():
        raise RuntimeError('以前の検証データが残っています。新しい出力先が必要です')

def test(build, require_cloud, rhi=None):
    exe = build / 'Windows' / 'Ward.exe'
    for f in (exe, exe.parent / 'FaceTrack.py', exe.parent / 'FaceCapture.cmd'):
        if not f.is_file():
            raise RuntimeError(f'Missing {f.name}')
    user = build / ('Test' if not rhi else 'Test-'+rhi)
    require_fresh(user)
    width, height = GAMEPLAY_SIZE
    run('Test-'+(rhi or 'default')+' Windows build', [exe, '-unattended', '-RenderOffscreen', f'-ResX={width}',
        f'-ResY={height}', '-windowed', '-ForceRes', '-WardTest', '-NoSound', f'-UserDir={user}']+(['-'+rhi] if rhi else []), timeout=300)
    saved = user / 'Saved'
    runtime=(saved/'Runtime.txt').read_text(encoding='utf-8-sig').strip()
    engine, _, backend = runtime.partition(' ')
    if not re.fullmatch(r'5\.9\.\d+', engine) or backend.lower()!=(rhi or 'd3d11'):
        raise RuntimeError(f'Unexpected runtime {runtime}, requested {rhi or "d3d11"}')
    cases = {}
    for line in (saved/'Cases.txt').read_text(encoding='utf-8-sig').splitlines():
        key, _, value = line.partition('=')
        if not key or key in cases:
            raise RuntimeError(f'Invalid or duplicate in-game assertions: {key}')
        cases[key]=value
    if not REQUIRED.issubset(cases) or any(v!='1' for v in cases.values()):
        raise RuntimeError(f'In-game assertions failed {cases}')
    reports = []
    for i in range(6):
        data = (saved / f'RigTest{i}.txt').read_text(encoding='utf-8-sig')
        stats = dict(pair.split('=', 1) for pair in data.split())
        peak = float(stats['PeakCm'])
        if (int(stats['Style'])!=i or int(stats['Mapped']) < 1 or int(stats['Controls']) < 21 or
                not math.isfinite(peak) or peak <= 0 or
                (require_cloud and (stats['Individual'] != '1' or int(stats['Shapes'])<1 or
                                    not 0 < float(stats['MorphCm']) < 10))):
            raise RuntimeError(f'Invalid rig {i}: {data}')
        reports.append(stats)
    manifest = gameplay_manifest(saved)
    check_neck_motion(saved,require_cloud)
    (user/"manifest.json").write_text(json.dumps(manifest,indent=2), encoding="utf-8")
    return reports


def gameplay_manifest(saved, *, steam_evidence=False):
    # Steam候補ではWindowsサブフォルダーを省いて保存する。検証条件は撮影直後と同じに保つ。
    folder = saved / ('Screenshots' if steam_evidence else 'Screenshots/Windows')
    _, _, rhi = (saved/"Runtime.txt").read_text(encoding="utf-8-sig").strip().partition(" ")
    rows = []
    seen = {}
    for t in GAMEPLAY_SHOTS:
        shot = folder / f'{t}.png'
        data = shot.read_bytes()
        try:
            # verify はチャンクの整合性のみを検査する。全画素の復号には再オープンが必要。
            with Image.open(io.BytesIO(data), formats=['PNG']) as png:
                if png.size != GAMEPLAY_SIZE or png.n_frames != 1:
                    raise RuntimeError(f'Bad screenshot {t}: expected one {GAMEPLAY_SIZE} frame, got {png.size}')
                png.verify()
            with Image.open(io.BytesIO(data)) as decoded:
                decoded.load()
                pixels = decoded.convert('RGB')
        except (OSError, SyntaxError, ValueError) as error:
            raise RuntimeError(f'Bad screenshot {t}: {error}') from error
        # 設定・キー画面などの単純な構図も許可し、ほぼ単色の画像だけを除外する。
        if max(ImageStat.Stat(pixels).stddev) < 2:
            raise RuntimeError(f'Blank screenshot {t}')
        if t in ('Ward1','Ward3','Ward6','Ward19','Ward42') or t in COMIC_SHOTS:
            check_camera_detail(pixels, shot.name)
        # PNGの圧縮設定やアルファ値が違っても、見えている同一フレームを検出する。
        digest = hashlib.sha256(pixels.tobytes()).digest()
        if digest in seen:
            raise RuntimeError(f'Duplicate gameplay screenshots: {seen[digest]} and {t}')
        seen[digest] = t
        rows.append(dict(file=shot.relative_to(saved).as_posix(), sha256=hashlib.sha256(data).hexdigest(), mode=t,
                         width=pixels.width, height=pixels.height, rhi=rhi.lower()))
    return dict(count=len(rows), screenshots=rows, captureValidated=True, visualReviewRequired=True)


def check_neck_motion(saved,require_cloud):
    motions=('turn','lookUp','nod','run','throw','cart','hurt')
    missing={(str(i),m) for i in range(6) for m in motions}
    with (saved/'NeckRim.csv').open(encoding='utf-8-sig',newline='') as f:
        for row in csv.DictReader(f):
            key=(row['Style'],row['Motion'])
            if (key not in missing or int(row['UniqueRim'])!=50 or not 0<=int(row['Frame'])<=10 or
                    not 0<=float(row['PeakGapCm'])<.001 or not 0<=float(row['NormalError'])<.001):
                raise RuntimeError(f'Invalid neck sample {row}')
            missing.remove(key)
    if missing:
        raise RuntimeError(f'Missing neck motions {missing}')
    if require_cloud:
        expected={(str(i), name) for i in range(6) for name in ('Smile','Jaw')}
        with (saved/'ExpressionDelta.csv').open(encoding='utf-8-sig',newline='') as f:
            for row in csv.DictReader(f):
                key=(row['Style'],row['Expression'])
                delta=float(row['PeakDeltaCm'])
                if key not in expected or int(row['ChangedVertices'])<=0 or not math.isfinite(delta) or delta<=0:
                    raise RuntimeError(f'Invalid expression delta {row}')
                expected.remove(key)
        if expected:
            raise RuntimeError(f'Missing expression deltas {expected}')


def preflight(cloud):
    if shutil.disk_usage(ROOT).free<5*1024**3:
        raise RuntimeError('作業用の空き容量が5 GiB未満です')
    if cloud:
        data=UE/'Plugins/MetaHuman/MetaHumanCharacter/Content/Optional'
        incomplete=[name for name in ('Body','Grooms','Presets','BodyTextures','TextureSynthesis')
                    if not any(x.is_file() and x.stat().st_size for x in (data/name).rglob({'Body':'*.dna','TextureSynthesis':'*.ar'}.get(name,'*.uasset')))]
        if incomplete:
            raise RuntimeError('Epic Launcherで MetaHuman Creator Core Data を確認してください。不足分 '+', '.join(incomplete))
    return AssetAudit.scans(ROOT)

def hash_file(path):
    digest=hashlib.sha256()
    with Path(path).open("rb") as source:
        for part in iter(lambda:source.read(1024*1024),b""):
            digest.update(part)
    return digest.hexdigest()

def source_revision():
    def git(*args):
        return subprocess.check_output(["git",*args],cwd=ROOT,text=True).strip()
    revision=git("rev-parse","HEAD")
    if git("status","--porcelain","--untracked-files=no"):
        raise RuntimeError("Steam候補のソースに未コミット変更があります。先にコミットしてください")
    return revision

def check_windows_payload(win):
    for exe in (win/"Ward.exe",win/"Ward/Binaries/Win64/Ward-Win64-Shipping.exe"):
        with exe.open("rb") as handle:
            if handle.read(2)!=b"MZ":raise RuntimeError(f"Not a PE executable: {exe}")
    paks=win/"Ward/Content/Paks"
    if not any(p.is_file() and p.stat().st_size>0 for p in paks.glob("*.pak")) and not (
        any(p.stat().st_size>0 for p in paks.glob("*.utoc")) and any(p.stat().st_size>0 for p in paks.glob("*.ucas"))):
        raise RuntimeError("Missing packaged game content")

def release_suite(stage):
    # These are real runtime jobs, never mock a successful result in a release.
    exe=stage/"Windows/Ward.exe"
    for name,flag in (("Series","-WardSeries"),("Matrix","-WardMatrix")):
        user=stage/name
        require_fresh(user)
        run(name+" game simulation",[exe,flag,"-RenderOffscreen","-windowed","-ResX=1280","-ResY=720",
            "-unattended","-NoSound",f"-UserDir={user}"],timeout=7200)
    series=stage/"Series/Saved/Series.csv"
    matrix=stage/"Matrix/Saved/Matrix.csv"
    benchmark=stage/"Groom1080.csv"
    validate_series(series)
    summary=validate_matrix(matrix)
    run("Benchmark Windows",[sys.executable,ROOT/"Tools/Benchmark.py",exe,"--output",benchmark],timeout=2100)
    validate_groom1080(benchmark)
    return {"Series.csv":series,"Matrix.csv":matrix,"Groom1080.csv":benchmark},summary

def asset_inventory(path):
    # Inventory identifies source materials; rights and licenses require separate manual evidence.
    candidates=[]
    for folder in ("Art","Content","Config","Source","Tools","Plugins"):
        root=ROOT/folder
        if root.is_dir():
            for item in root.rglob("*"):
                if item.is_file() and item.stat().st_size>0 and not item.is_symlink() and not any(
                        part in ("Binaries","Intermediate","__pycache__","Saved",".git") for part in item.relative_to(ROOT).parts):
                    candidates.append(item)
    with path.open("w",newline="",encoding="utf-8") as file:
        writer=csv.writer(file);writer.writerow(["Path","Size","SHA256"])
        for item in sorted(candidates):
            writer.writerow([item.relative_to(ROOT).as_posix(),item.stat().st_size,hash_file(item)])

def capture_graphics(stage):
    """Run all graphics gates against this package, with a fresh directory per suite."""
    from VisualQA import capture, capture_environment, capture_pose, capture_facility, capture_hand
    evidence = {}
    for suite, capture_fn in (("VisualQA",capture),("EnvironmentQA",capture_environment),("PoseQA",capture_pose),
                              ("FacilityQA",capture_facility),("HandQA",capture_hand)):
        status(f"Rendering {suite}")
        folder = stage / suite
        manifest = capture_fn(stage / "Windows/Ward.exe", folder)
        evidence[f"{suite}/manifest.json"] = folder / "manifest.json"
        evidence[f"{suite}/Saved/{suite}Complete.txt"] = folder / "Saved" / (suite + "Complete.txt")
        for entry in manifest["screenshots"]:
            # 画面ファイルとマニフェストを同じ階層のまま検証用に保管する。
            shot = folder / "Saved" / entry["file"]
            evidence[shot.relative_to(stage).as_posix()] = shot
    evidence["VisualQA/Saved/VisualSeam.csv"] = stage / "VisualQA/Saved/VisualSeam.csv"
    return evidence


def release(args, *, on_stage=None):
    global UE
    status('UE 5.9 の事前確認')
    steam=getattr(args,"steam",False)
    if steam and sys.platform!="win32":
        raise RuntimeError("Steam候補は実際の Windows + UE 5.9 環境でのみ生成できます")
    revision=source_revision() if steam else None
    UE = find_engine()
    engine_version = read_engine_version(UE)
    status("UE " + ".".join(map(str, engine_version)))
    preflight(args.cloud and not all(h.is_file() for h in HEADS))
    strict = args.cloud or args.verify_cloud or args.rebuild_cast or steam
    if args.rebuild_cast:
        check_heads()
    if steam:
        if engine_version[:2]!=(5,9):raise RuntimeError("Steam候補には UE 5.9 が必要です")
        check_heads()
    if not args.verify_cloud and not args.test_local:
        run('Build Editor', ['cmd.exe', '/d', '/c', 'Build.cmd'], {'WARD_ENGINE':str(UE)})
        if args.cloud and not all(h.is_file() for h in HEADS):
            run('AutoRig - complete Epic sign-in in the browser if prompted',
                [UE / 'Binaries/Win64/UnrealEditor-Cmd.exe', ROOT / 'Ward.uproject',
                 f'-ExecutePythonScript={ROOT / "Tools/AutoRig.py"}',
                 '-nullrhi', '-unattended', '-nosplash', '-nop4', '-stdout'],
                {'WARD_EPIC_RIG': '1'}, timeout=7200)
    if strict:
        check_heads()
        run('CheckCast blendshapes', [
            UE / 'Binaries/Win64/UnrealEditor-Cmd.exe', ROOT / 'Ward.uproject',
            '-run=pythonscript', f'-script={ROOT / "Tools/CheckCast.py"}',
            '-nullrhi', '-unattended', '-nosplash', '-nop4', '-stdout'])
    if not (args.test_local or args.verify_cloud):
        run('Prepare expressions', [UE / 'Binaries/Win64/UnrealEditor-Cmd.exe', ROOT / 'Ward.uproject',
             '-run=pythonscript', f'-script={ROOT / "Tools/BakeFaces.py"}',
             '-nullrhi', '-unattended', '-nosplash', '-nop4', '-stdout'])
        run('Resample expressions',[sys.executable,ROOT / 'Tools/Expressions.py'])
    # Build.cmd を省略する --test-local / --verify-cloud でもV4顔と予備モデルを照合する。
    AssetAudit.profile_packages(ROOT)
    run('CheckNeck geometry', [sys.executable, ROOT / 'Tools/CheckNeck.py'])
    name = archive_name(engine_version, strict)
    stage = Path(tempfile.mkdtemp(prefix=name+'-', dir=LOGS))
    if on_stage is not None:
        on_stage(stage)
    run('Package Shipping', ['cmd.exe','/d','/c','Package.cmd'], {'WARD_ARCHIVE': str(stage), 'WARD_ENGINE': str(UE)})
    if steam or getattr(args, "test_bundle", False):
        check_windows_payload(stage/"Windows")
    reports = test(stage,strict)
    graphics = capture_graphics(stage)
    if args.compare_rhi:
        for api in ('d3d11','d3d12'):
            test(stage,strict,api)
            target=stage/('Test-'+api)/'Saved'
            for key in ('Ward1','Ward3','Ward6','Ward14','Ward42','Curtain') + COMIC_SHOTS:
                screenshot=target/'Screenshots/Windows'/(key+'.png')
                shutil.copyfile(screenshot, DIST/f'UE59-{api}-{key}.png')
                graphics[f'RHI/{api}/{key}.png']=screenshot
            graphics[f'RHI/{api}/Runtime.txt']=target/'Runtime.txt'
    if steam:
        evidence,summary=release_suite(stage)
        evidence.update(graphics)
        if source_revision()!=revision:raise RuntimeError("ビルド中にソースのコミットが変更されました")
        inventory=stage/"AssetInventory.csv"
        asset_inventory(inventory);evidence[inventory.name]=inventory
        for item in sorted((stage/"Test/Saved").glob("RigTest*.txt")):
            evidence[item.name]=item
        for name_of_check in ("Runtime.txt","NeckRim.csv","ExpressionDelta.csv","Cases.txt"):
            evidence[name_of_check]=stage/"Test/Saved"/name_of_check
        evidence["ReplayTrace.txt"]=stage/"Test/Saved/ReplayTrace.txt"
        for item in sorted((stage/"Test/Saved/Screenshots/Windows").glob("*.png")):
            evidence["Screenshots/"+item.name]=item
        for log in ("Build","CheckCast","Prepare","Resample","CheckNeck","Package","Test","Series","Matrix","Benchmark"):
            evidence["Logs/"+log+".log"]=LOGS/(("Test-default" if log=="Test" else log)+".log")
        destination=DIST/"SteamCandidates"/stage.name
        partial=destination.with_name(destination.name+".partial")
        partial.mkdir(parents=True,exist_ok=False)
        verify_and_archive(stage,name,strict,engine_version,destination=partial,
            evidence=evidence,summary=summary,revision=revision,reports=reports)
        from SteamGate import make_manual_template,validate_candidate
        validate_candidate(partial/(name+".json"))
        make_manual_template(partial/(name+".json"),partial/"ManualChecks.json")
        partial.rename(destination)
        status(f"Automated Steam candidate: {destination.name}; manual/rights/Steam review pending")
    elif getattr(args, "test_bundle", False):
        # 試合・画像・性能検査がすべて成功した後に WindowsBundle が配布用ZIPを確定する。
        status("撮影完了。テスト版の作成は追加検査待ちです。")
    else:
        verify_and_archive(stage, name, strict, engine_version, reports=reports)
    return stage


def archive_name(version, strict):
    # Preserve the established 5.8 filenames and never overwrite them from 5.9.
    prefix = 'Ward03' if version[:2] == (5, 8) else f'Ward03-UE{version[0]}.{version[1]}'
    return prefix + ('-MetaHuman' if strict else '-Local')


def verify_and_archive(stage, name, strict, engine_version, *, destination=None,
                       evidence=None,summary=None,revision=None,reports=None):
    if reports is None:reports=test(stage,strict)
    destination=DIST if destination is None else destination
    status('Checking Windows archive')
    temp = stage / (name + '.zip')
    with zipfile.ZipFile(temp, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for file in sorted((stage / 'Windows').rglob('*')):
            if file.is_file():
                z.write(file, file.relative_to(stage))
    with zipfile.ZipFile(temp) as z:
        bad = z.testzip()
        if bad or 'Windows/Ward.exe' not in z.namelist():
            raise RuntimeError(f'Archive validation failed: {bad}')
    report=stage/(name+".json")
    metadata={"sha256":hash_file(temp),"rigs":reports,
        "cases":(stage/"Test/Saved/Cases.txt").read_text(encoding="utf-8-sig").splitlines(),
        "cloudRequired":strict,"engineVersion":".".join(map(str,engine_version)),
        "finished":datetime.datetime.now(datetime.timezone.utc).isoformat()}
    metadata["visualReviewRequired"]=True
    metadata["renderTests"]={
        folder.name:(folder/"Saved/Runtime.txt").read_text(encoding="utf-8-sig").strip()
        for folder in stage.glob("Test*") if (folder/"Saved/Runtime.txt").is_file()}
    try:
        def git(*args):
            return subprocess.check_output(["git",*args], cwd=ROOT, stderr=subprocess.DEVNULL, text=True).strip()
        metadata["source"]={"commit":git("rev-parse","HEAD"),
                            "modified":bool(git("status","--porcelain","--untracked-files=no"))}
    except (OSError,subprocess.CalledProcessError):
        metadata["source"]={}
    for suite,key in (("VisualQA","visualQA"),("EnvironmentQA","environmentQA"),("PoseQA","poseQA"),("FacilityQA","facilityQA"),
                      ("HandQA","handQA")):
        metadata[key] = ("Evidence/"+suite+"/manifest.json" if evidence is not None
                         else str(stage/suite/"manifest.json"))
    if evidence is not None:
        hashes={}
        for relative,source in evidence.items():
            target=destination/"Evidence"/relative
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(source,target);hashes[relative]=hash_file(target)
        metadata.update({"schema":2,"candidateType":"steam-automated","sourceCommit":revision,
            "archive":temp.name,"seriesRuns":90,"matrixRuns":90,"matrixSummary":summary,"evidence":hashes})
    report.write_text(json.dumps(metadata,indent=2),encoding="utf-8")
    temp.replace(destination/temp.name)
    report.replace(destination/report.name)
    status(f'{"Archive built; final evidence check pending" if evidence is not None else "Passed"}: {name}.zip (6 rigs, game test, ZIP CRC). Build: {stage.name}')


@contextmanager
def build_lock(path):
    # 例外で中断した場合も同じバイト範囲を必ず解放する。
    with path.open('a+b') as lock:
        if sys.platform == 'win32':
            import msvcrt
            def change_lock(acquire):
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK if acquire else msvcrt.LK_UNLCK, 1)
        else:
            import fcntl
            def change_lock(acquire):
                fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB if acquire else fcntl.LOCK_UN)
        try:
            change_lock(True)
        except OSError as error:
            raise RuntimeError('すでにビルドが実行中です。二重起動を中止しました。') from error
        try:
            yield
        finally:
            change_lock(False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--cloud', action='store_true')
    mode.add_argument('--verify-cloud', action='store_true')
    mode.add_argument('--local', action='store_true')
    mode.add_argument('--test-local', action='store_true')
    mode.add_argument('--steam', action='store_true', help='local strict UE 5.9 candidate with full automated suite; never uploads')
    mode.add_argument('--rebuild-cast', action='store_true', help='rebuild using the six existing local DNA profiles')
    parser.add_argument('--compare-rhi',action='store_true',help='add D3D11 and D3D12 runtime checks')
    args = parser.parse_args()
    if sys.platform!="win32":
        parser.exit(1,"Windows + matching Unreal Engine is required for an actual build.\n")
    with build_lock(LOGS / 'build.lock'):
        try:
            release(args)
        except Exception as error:
            status(f'処理を停止しました。直前の工程 {STATUS.read_text(encoding="utf8").strip()[-100:] if STATUS.exists() else "事前確認"} / {error}')
            raise
