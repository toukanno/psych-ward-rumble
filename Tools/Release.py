"""Unreal 5.9 local release pipeline. Only --cloud can contact Epic for auto-rigging."""
import argparse
import csv
import re
import datetime
import hashlib
import json
import math
import msvcrt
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
UE = None
REQUIRED=set('UniqueSlotRole0 UniqueSlotRole1 UniqueSlotRole2 Respawn ClearShot DoorBoundary KnockWin FrozenScore Restart Timeout Draw Passing DoubleKO ExcludeKO Pair OneWaiting SevenSeconds HiddenSafe Pause Restore Abort FinalFrame Cleanup Practice Elbows KOBodyWall CameraHide CameraRecover CorrectiveDelta MatchLabel FinalRespawn SafeLane AimStable AimReplace AimShield ExcludePrivate AllyShot ShotDistance SlowClock BedCorners LockerCorners DoorGap WallSlide WindowLimit SeatLimit NeckRim FriendlyPush AimFade PillowRadius ThinWall WallImpact ImpactReset RoundTrips RoomTransfer BehindBed RetargetRoom KnockNotice TimeoutNotice ViewPrivacy NoStaleHint KnockOnce InterventionDelay ReliefNurse CameraCurtain CameraBed CameraSide CameraTurn CameraCeiling KnockReach Arrival DoorLanes Detour StableTurn CartClearance ParticipantNames LineupRoster SelectionFocus ResetRoute RigBindings SurfaceParams EyeShader OralRegions CollarContinuity WinkSides TongueJaw IdleBreath WallStop FootSeparation ReverseStride SideStep GaitBlend StartLean GroundContact DoubleSupport AnkleLevel FootPlant KneeFabric LipSeal MouthCorners JawAperture UniformDetails ForearmTwist RespawnHead PivotPlant SettledFeet KnockBoundary CaptureLifetime CapturePrecision CaptureRoute CaptureDetach CaptureLoss Fingers Grasp ReleaseGrip'.split())
STATUS = DIST / 'ReleaseStatus59.txt'
LOGS = ROOT / 'Saved' / 'Release'
LOGS.mkdir(parents=True, exist_ok=True)
HEADS = [ROOT / 'Content' / 'Real' / f'WardCast{i}_Head.uasset' for i in range(6)]


def status(msg):
    print(msg, flush=True)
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

def test(build, require_cloud, rhi=None):
    exe = build / 'Windows' / 'Ward.exe'
    for f in (exe, exe.parent / 'FaceTrack.py', exe.parent / 'FaceCapture.cmd'):
        if not f.is_file():
            raise RuntimeError(f'Missing {f.name}')
    user = build / ('Test' if not rhi else 'Test-'+rhi)
    require_fresh(user)
    run('Test-'+(rhi or 'default')+' Windows build', [exe, '-unattended', '-RenderOffscreen', '-ResX=1280',
        '-ResY=720', '-windowed', '-WardTest', '-NoSound', f'-UserDir={user}']+(['-'+rhi] if rhi else []), timeout=300)
    saved = user / 'Saved'
    runtime=(saved/'Runtime.txt').read_text(encoding='utf-8-sig').strip()
    engine,backend=runtime.split(maxsplit=1)
    if not engine.startswith('5.9.') or backend.lower()!=(rhi or 'd3d11'):
        raise RuntimeError(f'Unexpected runtime {runtime}, requested {rhi or "d3d11"}')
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
    for t in ('Ward1', 'Ward3', 'Ward6', 'Ward15', 'Ward19', 'Ward42', 'Curtain'):
        shot = saved / 'Screenshots' / 'Windows' / f'{t}.png'
        if not shot.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
            raise RuntimeError(f'Bad screenshot {t}')
        if t in ('Ward1','Ward3','Ward6','Ward19','Ward42'):
            check_view(shot)
    if require_cloud:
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
    cases=dict(pair.split('=') for pair in (saved/'Cases.txt').read_text(encoding='utf-8-sig').splitlines())
    if not REQUIRED.issubset(cases) or any(v!='1' for v in cases.values()):
        raise RuntimeError(f'In-game assertions failed {cases}')
    return reports

def preflight(cloud):
    if shutil.disk_usage(ROOT).free<5*1024**3:
        raise RuntimeError('作業用の空き容量が5 GiB未満です')
    if cloud:
        data=UE/'Plugins/MetaHuman/MetaHumanCharacter/Content/Optional'
        incomplete=[name for name in ('Body','Grooms','Presets','BodyTextures','TextureSynthesis')
                    if not any(x.is_file() and x.stat().st_size for x in (data/name).rglob({'Body':'*.dna','TextureSynthesis':'*.ar'}.get(name,'*.uasset')))]
        if incomplete:
            raise RuntimeError('Epic Launcherで MetaHuman Creator Core Data を確認してください。不足分 '+', '.join(incomplete))

def release(args):
    global UE
    status("UE 5.9 のインストール確認")
    UE = find_engine()
    version=json.loads((UE/'Build/Build.version').read_text(encoding='utf-8-sig'))
    status(f"UE 5.9.{version['PatchVersion']}")
    status('事前確認')
    preflight(args.cloud and not all(h.is_file() for h in HEADS))
    strict = args.cloud or args.verify_cloud or args.rebuild_cast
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
    detail=['M_WardSkin'+str(i) for i in range(6)]+['M_WardEye']
    if not all((ROOT/'Content'/'Real'/(name+'.uasset')).is_file() for name in detail):
        run('PortraitDetail 表情と肌のマテリアル', [
            UE / 'Binaries/Win64/UnrealEditor-Cmd.exe', ROOT / 'Ward.uproject',
            '-run=pythonscript', f'-script={ROOT / "Tools/PortraitDetail.py"}',
            '-AllowCommandletRendering','-RenderOffscreen','-d3d11','-unattended','-nop4','-nosplash','-stdout'])
    run('CheckNeck geometry', [sys.executable, ROOT / 'Tools/CheckNeck.py'])
    name = 'Ward03-UE59-MetaHuman' if strict else 'Ward03-UE59-Local'
    stage = Path(tempfile.mkdtemp(prefix=name+'-', dir=LOGS))
    run('Package Shipping', ['cmd.exe','/d','/c','Package.cmd'], {'WARD_ARCHIVE': str(stage)})
    verify_and_archive(stage, name, strict, args.compare_rhi)


def verify_and_archive(stage, name, strict, compare_rhi=False):
    reports = test(stage, strict)
    if compare_rhi:
        for api in ['d3d11','d3d12']:
            test(stage,strict,api)
            target=stage/('Test-'+api)/'Saved/Screenshots/Windows'
            for key in ['Ward1','Ward3','Ward6','Ward14','Ward42','Curtain']:
                shutil.copyfile(target/(key+'.png'),DIST/f'UE59-{api}-{key}.png')
    status('Windows配布版の圧縮と破損検査')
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
    git={}
    try:
        def revision(*args):
            return subprocess.check_output(['git',*args],cwd=ROOT,stderr=subprocess.DEVNULL).decode().strip()
        git={'commit':revision('rev-parse','HEAD'), 'modified':bool(revision('status','--porcelain'))}
    except (OSError,subprocess.CalledProcessError):pass
    report.write_text(json.dumps({'sha256':sha.hexdigest(),'source':git,'renderTests':{
            folder.name:(folder/'Saved/Runtime.txt').read_text(encoding='utf-8-sig').strip()
            for folder in stage.glob('Test*') if (folder/'Saved/Runtime.txt').exists()},
        'engine':json.loads((UE/'Build/Build.version').read_text(encoding='utf-8-sig')), 'rigs':reports,
        'cases':(stage/'Test/Saved/Cases.txt').read_text(encoding='utf-8-sig').splitlines(),
        'cloudRequired':strict,'finished':datetime.datetime.now().isoformat()}, indent=2))
    temp.replace(DIST / temp.name)
    report.replace(DIST / report.name)
    status(f'Passed: {name}.zip (6 rigs, game test, ZIP CRC). Build: {stage.name}')


from contextlib import contextmanager

@contextmanager
def build_lock(path):
    with path.open('a+b') as lock:
        lock.seek(0)
        try:
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError as error:
            raise RuntimeError('すでにビルドが実行中です。二重起動を中止しました。') from error
        try:
            yield
        finally:
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--cloud', action='store_true')
    mode.add_argument('--rebuild-cast', action='store_true')
    mode.add_argument('--verify-cloud', action='store_true')
    mode.add_argument('--local', action='store_true')
    mode.add_argument('--test-local', action='store_true')
    parser.add_argument('--compare-rhi',action='store_true')
    args = parser.parse_args()
    with build_lock(LOGS/'build.lock'):
        try:
            release(args)
        except Exception as error:
            status(f'処理を停止しました。直前の工程 {STATUS.read_text(encoding="utf8").strip()[-100:] if STATUS.exists() else "事前確認"} / {error}')
            raise
