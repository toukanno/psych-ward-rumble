"""Unreal 5.8 local release pipeline. Only --cloud can contact Epic for auto-rigging."""
import argparse
import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile
from PIL import Image,ImageStat

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / 'Dist'
DIST.mkdir(exist_ok=True)
from EnginePath import find_engine
import shutil
UE = None  # Resolve only when actually building; offline tests do not require UE.
REQUIRED=set('UniqueSlotRole0 UniqueSlotRole1 UniqueSlotRole2 Respawn ClearShot DoorBoundary KnockWin FrozenScore Restart Timeout Draw Passing DoubleKO ExcludeKO Pair OneWaiting SevenSeconds HiddenSafe Pause Restore Abort FinalFrame Cleanup Practice Elbows Knees'.split())
STATUS = DIST / 'ReleaseStatus.txt'
LOGS = ROOT / 'Saved' / 'Release'
LOGS.mkdir(parents=True, exist_ok=True)
HEADS = [ROOT / 'Content' / 'Real' / f'WardCast{i}_Head.uasset' for i in range(6)]


def status(msg):
    print(msg, flush=True)
    temp = STATUS.with_suffix('.tmp')
    temp.write_text(f'{datetime.datetime.now():%Y-%m-%d %H:%M:%S}  {msg}\n', encoding='utf-8')
    temp.replace(STATUS)


def run(label, cmd, env=None, timeout=3600):
    status(label)
    log = LOGS / (label.split()[0] + '.log')
    with log.open('wb') as output:
        result = subprocess.run(cmd, cwd=ROOT, env={**os.environ, **(env or {})},
                                stdout=output, stderr=subprocess.STDOUT, timeout=timeout)
    if result.returncode:
        raise RuntimeError(f'{label} failed ({result.returncode}). See {log}')


def check_heads():
    missing = [h.name for h in HEADS if not h.is_file() or not h.stat().st_size]
    if missing:
        raise RuntimeError('Missing character DNA: ' + ', '.join(missing))
    if len({hashlib.sha256(h.read_bytes()).digest() for h in HEADS}) != 6:
        raise RuntimeError('Duplicate character DNA files')


def check_view(shot):
    # Ignore score and action bars. Test tile detail across the field, not average HUD brightness.
    with Image.open(shot) as im:
        im.load()
        w,h=im.size
        if im.format!='PNG' or w<320 or h<180:
            raise RuntimeError(f'Bad screenshot {shot.name}')
        gray=im.convert('L').crop((0,h//5,w,4*h//5)).resize((160,90))
        textured=sum(ImageStat.Stat(gray.crop((x,y,x+20,y+15))).stddev[0]>6
                     for y in range(0,90,15) for x in range(0,160,20))
        if textured<9:
            raise RuntimeError(f'Obstructed camera {shot.name}: {textured} detailed tiles')

def require_fresh(user):
    if (user/'Saved').exists():
        raise RuntimeError('以前の検証データが残っています。新しい出力先が必要です')

def test(build, require_cloud):
    exe = build / 'Windows' / 'Ward.exe'
    for f in (exe, exe.parent / 'FaceTrack.py', exe.parent / 'FaceCapture.cmd'):
        if not f.is_file():
            raise RuntimeError(f'Missing {f.name}')
    user = build / 'Test'
    require_fresh(user)
    run('Test Windows build', [exe, '-unattended', '-RenderOffscreen', '-ResX=1280',
        '-ResY=720', '-windowed', '-WardTest', '-NoSound', f'-UserDir={user}'], timeout=300)
    saved = user / 'Saved'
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
    for t in (*[f'Ward{n}' for n in (1,3,4,6,7,8,9,12,13,14,15,16,19,22,24,25,42)], 'Curtain','Settings','Keys'):
        shot = saved / 'Screenshots' / 'Windows' / f'{t}.png'
        if not shot.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
            raise RuntimeError(f'Bad screenshot {t}')
        with Image.open(shot) as decoded:
            decoded.verify()
        if t in ('Ward1','Ward3','Ward6','Ward19','Ward42'):
            check_view(shot)
    # 同じケースの再実行で、それ以前の失敗を上書きしない。
    cases=[pair.split('=',1) for pair in (saved/'Cases.txt').read_text(encoding='utf-8-sig').splitlines()]
    if not REQUIRED.issubset(row[0] for row in cases) or any(len(row)!=2 or row[1]!='1' for row in cases):
        raise RuntimeError(f'In-game assertions failed {cases}')
    return reports

def preflight(cloud):
    if shutil.disk_usage(ROOT).free<5*1024**3:
        raise RuntimeError('作業用の空き容量が5 GiB未満です')
    if cloud and not (UE/'Plugins/MetaHuman/MetaHumanCharacter/Content/Optional').is_dir():
        raise RuntimeError('Epic Launcherで MetaHuman Creator Core Data を追加してください')

def release(args):
    global UE
    UE = find_engine()
    status('事前確認')
    preflight(args.cloud and not all(h.is_file() for h in HEADS))
    strict = args.cloud or args.verify_cloud
    if not args.verify_cloud and not args.test_local:
        run('Build Editor', ['cmd.exe', '/d', '/c', 'Build.cmd'])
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
    run('CheckNeck geometry', [sys.executable, ROOT / 'Tools/CheckNeck.py'])
    name = 'Ward03-MetaHuman' if strict else 'Ward03-Local'
    stage = Path(tempfile.mkdtemp(prefix=name+'-', dir=LOGS))
    run('Package Shipping', ['cmd.exe','/d','/c','Package.cmd'], {'WARD_ARCHIVE': str(stage)})
    from VisualQA import capture, capture_environment, capture_pose, capture_facility, capture_hand
    reference=capture(stage/'Windows/Ward.exe',stage/'VisualQA')
    capture_environment(stage/'Windows/Ward.exe',stage/'EnvironmentQA')
    capture_pose(stage/'Windows/Ward.exe',stage/'PoseQA')
    capture_facility(stage/'Windows/Ward.exe',stage/'FacilityQA')
    capture_hand(stage/'Windows/Ward.exe',stage/'HandQA')
    if args.graphics_preview:
        from VisualQA import capture_door
        capture_door(stage/'Windows/Ward.exe',stage/'DoorQA')
        status('Throw QA - shoulders and neck')
        capture(stage/'Windows/Ward.exe',stage/'ThrowQA',throws=True)
        preview_torso(stage,reference)
        preview_changes(stage)
    verify_and_archive(stage, name, strict)
    if args.stage_receipt:
        # 同時実行時も自分が検査したビルドだけを呼び出し元に知らせる。
        with args.stage_receipt.open('x',encoding='utf8') as receipt:
            receipt.write(str(stage.resolve()))


def preview_torso(stage,reference):
    """同一の実行ファイルで通常撮影済みの180構図を使い、胴体だけを切り替える。"""
    from VisualQA import capture, compare, verify_manifest, verify_torso_report
    before,after=stage/'VisualQA',stage/'TorsoQA'
    status('Torso QA - full vs reduced')
    reduced=capture(stage/'Windows/Ward.exe',after,torso_preview=True)
    report=compare(before/'Saved',after/'Saved',torso_preview=True)
    (stage/'TorsoComparison.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    # 単独でのリリース時にも、アーカイブを公開する前に証跡を照合する。
    verify_manifest(before,reference,{'torsoPreview':False})
    verify_manifest(after,reduced,{'torsoPreview':True})
    verify_torso_report(stage,{'VisualQA':reference,'TorsoQA':reduced})


def preview_changes(stage):
    '''同一ビルドで追加表現のみ切り替え、各視点の画像差分を残す。'''
    from VisualQA import capture, compare
    exe = stage / 'Windows/Ward.exe'
    before, after = stage / 'DetailBefore', stage / 'DetailAfter'
    status('Detail QA - reference')
    capture(exe, before, details=True)
    status('Detail QA - preview')
    capture(exe, after, details=True, face_details=True, secondary=True, socks=True)
    report = compare(before/'Saved', after/'Saved', details=True)
    report['mode'] = 'preview-flags-same-build'
    (stage/'DetailComparison.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    # 全画素が同一なら比較が成立していない。見た目の良否は実画像で判定する。
    # 平均差はレポート用に丸められるため、RGB の完全一致フラグを使う。
    if not any(row['identical'] is False for row in report['comparison']):
        raise RuntimeError('No pixel change in any of the detail QA pairs')


def verify_and_archive(stage, name, strict):
    reports = test(stage, strict)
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
    sha = hashlib.sha256()
    with temp.open('rb') as source:
        for part in iter(lambda: source.read(1024*1024), b''):
            sha.update(part)
    report = stage / (name + '.json')
    report.write_text(json.dumps({'sha256':sha.hexdigest(), 'rigs':reports,
        'cases':(stage/'Test/Saved/Cases.txt').read_text(encoding='utf-8-sig').splitlines(),
        'cloudRequired':strict,'visualReviewRequired':True,
        'doorPreview':str(stage/'DoorQA/manifest.json') if (stage/'DoorQA/manifest.json').is_file() else None,
        'throwQA':str(stage/'ThrowQA/manifest.json') if (stage/'ThrowQA/manifest.json').is_file() else None,
        'torsoQA':str(stage/'TorsoQA/manifest.json') if (stage/'TorsoQA/manifest.json').is_file() else None,
        'torsoComparison':str(stage/'TorsoComparison.json') if (stage/'TorsoComparison.json').is_file() else None,
        'detailComparison':str(stage/'DetailComparison.json') if (stage/'DetailComparison.json').is_file() else None,
        'visualQA':str(stage/'VisualQA/manifest.json'), 'environmentQA':str(stage/'EnvironmentQA/manifest.json'), 'poseQA':str(stage/'PoseQA/manifest.json'), 'facilityQA':str(stage/'FacilityQA/manifest.json'), 'handQA':str(stage/'HandQA/manifest.json'), 'finished':datetime.datetime.now().isoformat()}, indent=2))
    temp.replace(DIST / temp.name)
    report.replace(DIST / report.name)
    status(f'Passed: {name}.zip (6 rigs, game test, ZIP CRC). Build: {stage.name}')


if __name__ == '__main__':
    import msvcrt  # Actual Windows release only.
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--cloud', action='store_true')
    mode.add_argument('--verify-cloud', action='store_true')
    mode.add_argument('--local', action='store_true')
    mode.add_argument('--test-local', action='store_true')
    parser.add_argument('--graphics-preview', action='store_true',
                        help='Add 54 door shots, 72 throw close-ups, 180 torso comparisons and 108 detail pairs')
    parser.add_argument('--stage-receipt',type=Path,help=argparse.SUPPRESS)
    args = parser.parse_args()
    with (LOGS / 'build.lock').open('a+b') as lock:
        limit = time.monotonic() + 1800
        while True:
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if time.monotonic() > limit:
                    raise RuntimeError('Release already running')
                time.sleep(5)
        try:
            release(args)
        except Exception as error:
            status(f'処理を停止しました。直前の工程 {STATUS.read_text(encoding="utf8").strip()[-100:] if STATUS.exists() else "事前確認"} / {error}')
            raise
