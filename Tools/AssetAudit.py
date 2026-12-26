"""Inspect original scans and packaged renderer settings without altering images."""
import argparse
import json
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
DIMENSIONS = {f"Scan{i}": (1254,1254) if i<3 else (2172,724) if i<5 else (1774,887)
              for i in (0,1,2,3,4,5,6,8,9)}
PROFILE_DIMENSIONS = {name: (1254, 1254) for name in ("WardMenV1", "WardMenV2", "WardWomenV1")}
FACE_MATERIALS = [f"M_WardFaceSeamV4_{i}" for i in range(6)]
FALLBACK_MATERIALS = [f"M_WardWomenBodyV1_{i}" for i in range(3)]


def inspect_textures(root, dimensions):
    records=[]
    for name,size in dimensions.items():
        path=root/"Art"/(name+".png")
        with Image.open(path) as image:
            if image.format!="PNG" or image.size!=size:
                raise ValueError(f"UV layout mismatch: {path.name} expected {size}, got {image.size}")
            if name in PROFILE_DIMENSIONS and (image.mode!="RGB" or image.n_frames!=1):
                raise ValueError(f"Expected a single RGB portrait: {path.name}")
            image.verify()
        with Image.open(path) as image:
            image.load()
        w,h=size
        records.append(dict(asset=name,width=w,height=h,rgba8Bytes=w*h*4,fileBytes=path.stat().st_size))
    return records


def scans(root):
    # 元のスキャン一覧と横顔用アトラスの区別を保ち、両方の画像をデコードして検査する。
    records = inspect_textures(root, DIMENSIONS)
    profiles = inspect_textures(root, PROFILE_DIMENSIONS)
    return {"scans": records, "profiles": profiles,
            "level0RGBA8Bytes": sum(x["rgba8Bytes"] for x in records + profiles)}


def profile_packages(root):
    # 既存のV4顔と予備モデルの両方を検査し、Cook前の生成物サイズを記録する。
    packages = {}
    for name in (*PROFILE_DIMENSIONS, *FACE_MATERIALS, *FALLBACK_MATERIALS):
        path = root / "Content/Real" / (name + ".uasset")
        if not path.is_file() or not path.stat().st_size:
            raise RuntimeError(f"Generated asset missing or empty: {path}")
        packages[name] = path.stat().st_size
    return packages


def render_info(path):
    import csv
    with Path(path).open(encoding="utf-8-sig",newline="") as stream:
        values=list(csv.DictReader(stream))
    result={}
    for row in values:
        name=row["Setting"]
        if name in result or name not in {"r.Nanite","r.Nanite.ProjectEnabled","r.TextureStreaming",
                                          "r.Streaming.PoolSize","r.MotionBlurQuality","r.EyeAdaptationQuality"}:
            raise ValueError(f"Unexpected setting: {name}")
        result[name]=int(row["Value"]) if row["Value"]!="unavailable" else None
    if len(result)!=6:
        raise ValueError("Incomplete render diagnostics")
    # 設定値だけでは各メッシュでの Nanite 使用や、GPU実消費量の根拠にならない。
    return result


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--renderer",type=Path)
    args=parser.parse_args()
    result=scans(ROOT)
    if args.renderer:
        result["renderer"]=render_info(args.renderer)
    print(json.dumps(result,indent=2))
