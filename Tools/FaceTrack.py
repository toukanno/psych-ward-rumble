"""Opt-in local face tracking for Ward. Frames stay in memory."""
import math
import argparse, hashlib, os, struct, subprocess, tempfile, time, urllib.request
from pathlib import Path
import cv2
import mediapipe as mp

URL = "https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/1/face_landmarker.task"
SHA = "64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff"
CHANNELS = ["jawOpen"] + [
    name if name == "browInnerUp" else name + side
    for side in ("Left", "Right")
    for name in ("eyeBlink", "browInnerUp", "browDown", "mouthSmile", "mouthFrown",
                 "eyeSquint", "noseSneer", "browOuterUp", "cheekSquint", "mouthLowerDown")
]

def sample(scores):
    values=[float(scores.get(key,0.)) for key in CHANNELS]
    if not all(math.isfinite(v) for v in values):
        raise ValueError('Invalid expression')
    return [min(1.,max(0.,v)) for v in values]

def model(path):
    data = path.read_bytes() if path.exists() else urllib.request.urlopen(URL, timeout=60).read()
    if hashlib.sha256(data).hexdigest() != SHA:
        raise ValueError("Face model SHA-256 mismatch")
    if not path.exists():
        path.write_bytes(data)
    return data

def track(args, dst):
    vision = mp.tasks.vision
    options = vision.FaceLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_buffer=model(args.model)),
        running_mode=vision.RunningMode.VIDEO, output_face_blendshapes=True, num_faces=2)
    with vision.FaceLandmarker.create_from_options(options) as detector:
        cap = cv2.VideoCapture(args.device if args.camera else str(args.video))
        game = None
        try:
            if not cap.isOpened():
                raise RuntimeError("カメラの使用中のアプリを閉じ、Windows の権限を確認してください。" if args.camera else "動画を開けませんでした。")
            if args.camera:print(f"使用中のカメラ #{args.device} ({cap.getBackendName()})   F8 で停止",flush=True)
            fps = min(120, max(1, cap.get(cv2.CAP_PROP_FPS) or 30))
            multiple=False
            start = time.monotonic()
            old, count, found, previous = -1, 0, 0, None
            last_sample, repeats = None, 0
            while game is None or game.poll() is None:
                if dst.with_suffix(".stop").exists():break
                ok, frame = cap.read()
                if dst.with_suffix(".stop").exists():break
                if not ok:
                    if args.camera:
                        print("カメラの入力が途切れました。通常の表情に戻します。",flush=True)
                    if args.camera or args.once or not found:
                        break
                    previous = None
                    last_sample, repeats = None, 0
                    cap.set(cv2.CAP_PROP_POS_FRAMES, 0)
                    ok, frame = cap.read()
                    if not ok:
                        break
                if not args.camera:
                    time.sleep(max(0, start + count/fps - time.monotonic()))
                stamp = max(old+1, int((time.monotonic()-start)*1000))
                old, count = stamp, count+1
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                result = detector.detect_for_video(mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), stamp)
                # Never transfer a second person's expressions to the player.
                nfaces=len(result.face_blendshapes)
                if nfaces>1 and not multiple:
                    print("顔が複数映っています。1人になるまで表情入力を一時停止します。",flush=True)
                multiple=nfaces>1
                if nfaces==1:
                    scores = {s.category_name:s.score for s in result.face_blendshapes[0]}
                    values = sample(scores)
                    repeats = repeats+1 if values==last_sample else 1
                    last_sample = values
                    if repeats==60:
                        print("顔の入力が60フレーム変化していません。",flush=True)
                    if repeats>=60:
                        previous=None
                        dst.unlink(missing_ok=True)
                        continue
                    if previous:
                        values = [a*.75+b*.25 for a,b in zip(values, previous)]
                    previous = values
                    tmp = dst.with_suffix(".tmp")
                    tmp.write_bytes(struct.pack("<21f", *values))
                    try:
                        tmp.replace(dst)
                    except PermissionError:
                        continue
                    found += 1
                    if found == 1:
                        print("Face detected. Tracking locally.", flush=True)
                        if args.game:
                            game = subprocess.Popen([str(args.game.resolve()), "-WardFace="+str(dst.resolve()),"-WardCaptureActive"])
                else:
                    previous = None
                    last_sample, repeats = None, 0
                    try:
                        dst.unlink(missing_ok=True)
                    except PermissionError:
                        pass
                    if not found and time.monotonic()-start > 20:
                        break
            print(f"Tracked {found}/{count} frames")
            if not found:
                raise RuntimeError("No face detected")
        finally:
            cap.release()
            dst.unlink(missing_ok=True)

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--camera", action="store_true")
    source.add_argument("--video", type=Path)
    parser.add_argument("--device",type=int,default=0)
    parser.add_argument("--game", type=Path)
    parser.add_argument("--once", action="store_true")
    parser.add_argument("--model", type=Path, default=Path(__file__).with_name("face.task"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="WardFace-") as folder:
        try:
            track(args, Path(folder)/"current.ward")
        except (RuntimeError,ValueError,OSError,cv2.error) as exc:
            print(str(exc) if isinstance(exc,RuntimeError) else "入力またはモデルを確認してください。",flush=True)
            raise SystemExit(1)
