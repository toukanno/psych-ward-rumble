"""Package the tested local game only after all graphics and simulation gates pass."""
import json
from pathlib import Path
import shutil
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED

import AssetAudit
import Release
from SteamGate import checked_entries

GUIDE = """WARD 03　精神病棟大乱闘　Windowsテスト版

ZIPをすべて展開し、Windowsフォルダー内のWard.exeを実行してください。
実行ファイルとその周囲のフォルダーは一緒に保管してください。
この版は1人用です。ゲームの起動にUnreal EditorやPythonは使いません。

1 患者　2 看護師　3 医師　／　Tab 患者の選択
WASD 移動　／　スペース・左クリック 枕投げ　／　左Shift・E 必殺技
Q 視点切替　／　F ノック　／　P 設定・一時停止・再開
医師・看護師は右クリックで布団返し。飛んできた通常の枕を0.35秒間に1個だけ返せます。再使用まで2秒。
試合後はVで珍プレー再生、Enterで再戦、Rで同じ乱数で再戦、Bで役の選択に戻ります。停止中・試合後はEscで終了します。

ゲームパッド（Ally Xなど）
十字キー 選択・設定変更　／　A 決定　／　Y 患者の選択
左スティック 移動　／　RT 枕投げ　／　A 必殺技　／　X ノック　／　Y 視点切替
START 設定・一時停止・再開　／　停止中と試合後はBで役変更、BACKで終了
医師・看護師はLTで布団返し。試合後はXで珍プレー再生、Aで再戦、LBで同じ乱数を使って再戦します。
珍プレーの再生中はV・Esc・パッドのX・Bで結果画面に戻ります。

携帯モード（試作）はWard.exeのあるフォルダーでPowerShellから .\\Ward.exe -WardHandheld を実行します。
対戦中は左上にFPSとフレーム時間、パッド操作時は下部に操作案内が出ます。
試合後は平均FPSとP99（描画間隔の99パーセンタイル、100件未満は --）を表示します。

不具合があれば、同梱のビルド番号、選んだ役、直前の操作を添えてお知らせください。
"""


def game_files(folder):
    # 自動検査で使った一時データや任意の顔入力ツールはテスターに渡さない。
    for path in sorted(folder.rglob("*")):
        if path.is_symlink() or path.resolve() != path:
            raise ValueError(f"Unexpected link in Windows build: {path.name}")
        if not path.is_file():
            continue
        relative = path.relative_to(folder)
        if ("saved" in (part.lower() for part in relative.parts)
                or path.name.lower() == "steam_appid.txt"
                or path.suffix.lower() in {".py", ".pyc", ".cmd", ".bat", ".log", ".dmp", ".pdb"}):
            continue
        yield path, "Windows/" + relative.as_posix()


def publish(root, stage, report, verify_inputs):
    """失敗時に過去の成功版を上書きしない。出力先と同じドライブで一括確定する。"""
    stage = stage.resolve()
    Release.check_windows_payload(stage/"Windows")
    # ビルド前の原画検査と一致することを確認。ハッシュも確定前に再検証する。
    if AssetAudit.scans(root) != report.get("assets"):
        raise RuntimeError("Source artwork changed since verification")
    packages = AssetAudit.profile_packages(root)
    builds = root/"Dist/TestBuilds"
    builds.mkdir(parents=True, exist_ok=True)
    run = report["run"]
    destination = builds/run
    if destination.exists():
        raise FileExistsError(destination)
    name = "Ward03-UE5.9-Test-" + run + ".zip"
    directory = Path(tempfile.mkdtemp(dir=builds, prefix=".partial-"))
    try:
        archive = directory/name
        with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=1) as bundle:
            for path, relative in game_files(stage/"Windows"):
                bundle.write(path, relative)
            instructions = GUIDE + f"\nビルド番号　{run}\nUE　{report['engine']}\n"
            if report.get("sourceCommit"):
                instructions += f"Gitコミット　{report['sourceCommit']}\n"
                if report.get("sourceWorkingTreeDirty"):
                    instructions += "ビルド時にコミット外の変更あり\n"
            bundle.writestr("Windows/README-JA.txt", instructions.encode("utf-8-sig"))
        with ZipFile(archive) as bundle:
            entries = checked_entries(bundle)
            for key in ("Ward.exe", "Ward/Binaries/Win64/Ward-Win64-Shipping.exe"):
                if key not in entries or not entries[key].file_size:
                    raise RuntimeError(f"Missing Windows executable: {key}")
            if bundle.testzip() is not None:
                raise RuntimeError("Windows test archive CRC error")
        digest = Release.hash_file(archive)
        (directory/(name+".sha256")).write_text(f"{digest}  {name}\n", encoding="ascii")
        metadata = {key: report[key] for key in ("run", "engine", "sourceSHA256", "generatedSHA256", "assets", "screenshots",
                                                "seriesMatches", "matrixMatches", "benchmark")}
        metadata.update(archive=name, sha256=digest, visualReviewRequired=True,
                        profileUassetBytes=packages,
                        sourceCommit=report.get("sourceCommit"),
                        sourceWorkingTreeDirty=report.get("sourceWorkingTreeDirty"))
        (directory/"Build.json").write_text(json.dumps(metadata, indent=2, allow_nan=False), encoding="utf8")
        # 圧縮中のソース変更も検出し、別バージョンの結果を混在させない。
        verify_inputs()
        directory.rename(destination)
    except BaseException:
        shutil.rmtree(directory, ignore_errors=True)
        raise
    return {"archive":str(destination/name), "sha256":digest}
