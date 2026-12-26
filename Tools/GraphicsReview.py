"""Create an offline Japanese contact sheet from an existing Ward QA stage."""
import argparse
import hashlib
from html import escape
import json
import os
from pathlib import Path
import re
import tempfile
from urllib.parse import quote
from zipfile import ZipFile

import VisualQA
from ReleaseEvidence import GAMEPLAY_SHOTS

SUITES = {
    "VisualQA": ("人物・首元", VisualQA.validate),
    "EnvironmentQA": ("照明・環境", VisualQA.validate_environment),
    "PoseQA": ("姿勢・動作", VisualQA.validate_pose),
    "FacilityQA": ("施設プレビュー", VisualQA.validate_facility),
    "HandQA": ("手のプレビュー", VisualQA.validate_hand),
}
LABELS = {
    "Curtain": "カーテン", "Settings": "設定", "Keys": "操作キー",
    "ComicSpill": "カート急停止・飛び出す枕", "ComicPatrol": "院長巡回・全員知らん顔",
    "ComicQuilt": "布団返し", "ComicApproved": "巨大ハンコ・承認済",
    "ComicRejected": "巨大ハンコ・要再提出", "ComicReplay": "珍プレー再生",
    **{f"Ward{n}": f"開始から {n} 秒" for n in range(1, 43)},
    "left-45": "左向き 45°", "right-45": "右向き 45°",
    "front": "正面", "left": "左", "right": "右", "rear": "背面", "high": "上から", "low": "下から",
    "full-idle": "全身・静止", "full-walk": "全身・歩行", "full-run": "全身・走行", "impact": "衝突",
    "night": "夜間", "brighter": "明るめ", "emergency": "非常灯", "dim": "薄暗い室内",
    "cinematic-rain": "雨", "flashlight": "懐中電灯", "reduced-effects": "演出軽減",
    "face": "顔", "window": "窓", "station": "スタッフ室", "west-wing": "西棟",
    "sit": "着席", "stand": "立ち上がり", "lie": "横になる", "roll": "寝返り", "pickup": "拾う",
    "consultation": "診察室", "dining": "食堂", "washroom": "洗面所", "stairs": "階段",
    "lift": "エレベーター", "exterior-day": "外観・昼", "exterior-night": "外観・夜",
    "consultation-dof": "診察室・被写界深度", "open": "開く", "relaxed": "自然な手", "grip": "握る",
}


def caption(row):
    parts = []
    for key, noun in (("portrait", "人物"), ("uniform", "制服")):
        if key in row:
            parts.append(f"{noun} {row[key] + 1}")
    for key in ("mode", "action", "scene", "pose", "view"):
        if key in row:
            value = row[key]
            parts.append(f"視点 {value + 1}" if isinstance(value, int) else LABELS.get(value, value))
    if "phase" in row:
        parts.append(f'動作 {row["phase"]:.0%}')
    if "exposure" in row:
        light = row["exposure"]
        parts.append(f'暗部 {light["nearBlack"]:.1%} ・ 明部 {light["nearWhite"]:.1%}')
    return " ／ ".join(parts)


def baseline_dirs(baseline):
    if not baseline:
        return {}
    path = Path(os.path.abspath(baseline))
    if path.name.lower() != "saved":
        path /= "Saved" if path.name.lower() == "visualqa" else "VisualQA/Saved"
    result = {"VisualQA": path}
    if path.parent.name.lower() == "visualqa":
        for suite in [*list(SUITES)[1:], "Test"]:
            folder = path.parent.parent / suite
            if (folder / "manifest.json").is_file():
                result[suite] = folder / "Saved"
    return result


def files(saved, suite):
    # 監視時のハッシュ計算でも、リンクをたどって他のフォルダーを読まない。
    folder = saved / "Screenshots/Windows"
    if folder.resolve() != folder:
        raise ValueError(f"Link outside capture directory: {folder}")
    paths = [saved.parent / "manifest.json", saved / (suite + "Complete.txt")]
    if suite == "VisualQA":
        paths.extend((saved / "VisualQAError.txt", saved / "VisualSeam.csv"))
    if suite == "Test":
        paths.append(saved / "Runtime.txt")
    paths.extend(sorted(folder.glob("*.png")))
    for path in paths:
        if path.resolve() != path:
            raise ValueError(f"Link outside capture directory: {path}")
    return paths


def read_shots(saved, suite, previous=False):
    manifest = files(saved, suite)[0]
    if previous and suite == "VisualQA" and not manifest.exists():
        data = VisualQA.validate(saved, baseline=True)
    else:
        data = json.loads(manifest.read_text(encoding="utf-8-sig"))
    shots = data["screenshots"]
    if (data.get("captureValidated") is not True or data.get("visualReviewRequired") is not True
            or not shots or data["count"] != len(shots)):
        raise ValueError(f"Incomplete manifest: {suite}")
    indexed = {}
    for row in shots:
        key = row["file"].replace("\\", "/")
        if not re.fullmatch(r"Screenshots/Windows/[A-Za-z0-9_]+\.png", key) or key in indexed:
            raise ValueError(f"Invalid or duplicate screenshot: {key!r}")
        indexed[key] = dict(row, file=key)
    if not previous:
        # 現在のデータは完了マーカー、構図ごとの画像、SHA-256、撮影条件を照合する。
        if suite == "Test":
            from Release import gameplay_manifest
            actual = gameplay_manifest(saved)
        else:
            actual = SUITES[suite][1](saved)
        checked = [dict(row, file=row["file"].replace("\\", "/")) for row in actual["screenshots"]]
        if indexed != {row["file"]: row for row in checked}:
            raise ValueError(f"Capture manifest mismatch: {suite}")
        return {row["file"]: row for row in checked}
    return indexed


def same_view(current, previous):
    def identity(row):
        return {k: v for k, v in row.items() if k not in ("sha256", "review", "exposure")}
    return previous is not None and identity(current) == identity(previous)


def picture(stage, path, title, previous_hash=None):
    if previous_hash:
        with path.open("rb") as f:
            data = f.read()
        if not data.startswith(b"\x89PNG\r\n\x1a\n") or hashlib.sha256(data).hexdigest() != previous_hash:
            raise ValueError(f"Baseline hash mismatch: {path.name}")
    try:
        relative = Path(os.path.relpath(path, stage)).as_posix()
    except ValueError:
        # 別ドライブ間では相対リンクを作れないため、既に照合した原本のみを複製する。
        if not previous_hash:
            raise
        relative = "Previous-" + previous_hash + ".png"
        target = stage / relative
        if target.exists():
            if target.resolve() != target or target.read_bytes() != data:
                raise ValueError(f"Unexpected baseline copy: {target}")
        else:
            with target.open("xb") as f:
                f.write(data)
    url = escape(quote(relative, safe="/"))
    label = "前回" if previous_hash else "今回"
    return (f'<a href="{url}"><img src="{url}" alt="{escape(label + " ／ " + title)}" '
            f'loading="lazy" decoding="async" width="1280" height="720"><span>{label}</span></a>')


HEAD = """<!doctype html>
<html lang="ja"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src 'self' file:; style-src 'unsafe-inline'; base-uri 'none'">
<title>病棟 ｜ 画面の確認</title>
<style>
*{box-sizing:border-box}html{color-scheme:dark;scroll-padding-top:1rem}
body{margin:auto;max-width:112rem;background:#10171d;color:#edf5f6;font:1rem/1.6 system-ui,sans-serif}
main,header{padding:0 clamp(1rem,3vw,3rem)}header{padding-top:2rem}
h1,h2,p{margin:.35rem 0}h1{font-size:clamp(1.6rem,4vw,2.45rem)}
p,small{color:#bdcbd1}strong{color:#fad186}a{color:#89e2d6}
a:focus-visible{outline:3px solid #ffdc85;outline-offset:3px}
nav,.section{display:flex;align-items:center;flex-wrap:wrap;gap:.65rem}
nav{margin:1.3rem 0}nav a{padding:.55rem .9rem;background:#203139;border-radius:.4rem;text-decoration:none}
nav a:hover{background:#334a51}.section{margin-top:2rem;justify-content:space-between}
h2{font-size:1.25rem}ul{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,19rem),1fr));
gap:1rem;list-style:none;margin:.5rem 0 2rem;padding:0}
ul.paired{grid-template-columns:repeat(auto-fit,minmax(min(100%,34rem),1fr))}
li{background:#1b262f;border-radius:.45rem;min-width:0}
h3{font-size:.94rem;font-weight:550;margin:0;padding:.55rem .7rem;overflow-wrap:anywhere}
.views{display:flex;flex-wrap:wrap;gap:2px}.views a{position:relative;flex:1 1 15rem;min-width:0}
img{display:block;width:100%;height:auto;aspect-ratio:16/9}
.views span{position:absolute;bottom:.45rem;left:.45rem;padding:.1rem .45rem;background:#080e14e8;
color:white;border-radius:.2rem;font-size:.8rem}.views a:hover{outline:2px solid #89e2d6}
</style></head><body><header id="top"><strong>目視確認が必要です</strong>
<h1>病棟の画面一覧</h1>"""


def export_frames(stage, destination, report):
    """通常の制服で各人物5方向とプレイ画面を原寸のまま取り出す。"""
    portraits = read_shots(stage / "VisualQA/Saved", "VisualQA")
    gameplay = read_shots(stage / "Test/Saved", "Test")
    views = ("right", "right-45", "front", "left-45", "left")
    frames = []
    for row in portraits.values():
        portrait = row["portrait"]
        uniform = portrait if portrait in (1, 2) else 0
        if row["uniform"] == uniform and row["view"] in views:
            frames.append(("VisualQA", row))
    frames.sort(key=lambda item: (item[1]["portrait"], views.index(item[1]["view"])))
    if len(frames) != 6 * len(views) or len(gameplay) != len(GAMEPLAY_SHOTS):
        raise ValueError("Incomplete portrait or gameplay review")
    frames.extend(("Test", row) for row in gameplay.values())
    review = {key: report[key] for key in ("run", "engine", "sourceSHA256")}
    review.update(visualReviewRequired=True, screenshots=[])
    archive = destination / "Ward03-Review.zip"
    partial = archive.with_suffix(".tmp")
    try:
        with ZipFile(partial, "x") as bundle:
            for suite, row in frames:
                data = (stage / suite / "Saved" / row["file"]).read_bytes()
                if hashlib.sha256(data).hexdigest() != row["sha256"]:
                    raise ValueError("Changed screenshot: " + row["file"])
                name = suite + "/" + Path(row["file"]).name
                bundle.writestr(name, data)
                review["screenshots"].append(dict(row, file=name))
            bundle.writestr("Review.json", json.dumps(review, indent=2))
            for path in ("Test/Saved/Runtime.txt", "VisualQA/Saved/VisualSeam.csv"):
                bundle.write(stage / path, Path(path).name)
        partial.replace(archive)
    finally:
        partial.unlink(missing_ok=True)
    return archive


def generate(stage, baseline=None):
    stage = Path(stage).resolve(strict=True)
    previous_dirs = baseline_dirs(baseline)
    nav, sections = [], []
    total = paired = 0
    legacy_framing = False
    # 旧形式の専用撮影だけの実行先にも対応する。
    groups = {key: value[0] for key, value in SUITES.items()}
    if (stage / "Test/manifest.json").is_file():
        groups["Test"] = "通常プレイ・設定・珍プレー"
    for suite, title in groups.items():
        saved = stage / suite / "Saved"
        rows = read_shots(saved, suite)
        older = previous_dirs.get(suite)
        prior = read_shots(older, suite, True) if older else {}
        if suite == "VisualQA":
            legacy_framing = bool(prior) and len(prior) != len(rows)
        cards = []
        matches = 0
        for key, row in rows.items():
            name = caption(row)
            views = ""
            if same_view(row, prior.get(key)):
                checksum = prior[key]["sha256"]
                if not isinstance(checksum, str) or not re.fullmatch("[0-9a-f]{64}", checksum):
                    raise ValueError(f"Invalid baseline hash: {key}")
                views += picture(stage, older / key, name, checksum)
                matches += 1
            views += picture(stage, saved / key, name)
            cards.append(f'<li><h3>{escape(name)}</h3><div class="views">{views}</div></li>')
        total += len(cards)
        paired += matches
        nav.append(f'<a href="#{suite}">{title}　{len(cards)}</a>')
        layout = ' class="paired"' if matches else ""
        sections.append(f'<section aria-labelledby="{suite}"><div class="section"><h2 id="{suite}">{title} '
                        f'<small>{len(cards)} 枚</small></h2><a href="#top">先頭に戻る</a></div>'
                        f'<ul{layout}>{"".join(cards)}</ul></section>')
    compare = f"　前回との比較 {paired} 組" if baseline else ""
    if legacy_framing:
        compare += "　旧版は人物の画角と姿勢が異なり、左右45°は今回のみです。"
    html = (HEAD + f'<p>今回 {total} 枚{compare}　画像を選ぶと原寸で開きます。</p>'
            f'<p>ビルド　{escape(stage.name)}</p><nav aria-label="撮影項目">{"".join(nav)}</nav>'
            f'</header><main>{"".join(sections)}</main></body></html>')
    out = stage / "GraphicsReview.html"
    tmp = tempfile.NamedTemporaryFile(dir=stage, mode="w", encoding="utf-8", delete=False)
    try:
        with tmp:
            tmp.write(html)
        Path(tmp.name).replace(out)
    finally:
        Path(tmp.name).unlink(missing_ok=True)
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("--baseline", type=Path, help="Previous stage or VisualQA/Saved")
    args = parser.parse_args()
    print(generate(args.stage, args.baseline))
