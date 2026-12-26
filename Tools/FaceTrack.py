"""Opt-in local face tracking for Ward. Frames stay in memory."""
import argparse, hashlib, math, struct, subprocess, tempfile, time, urllib.request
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

def model(path):
    data = path.read_bytes() if path.exists() else urllib.request.urlopen(URL, timeout=60).read()
    if hashlib.sha256(data).hexdigest() != SHA:
        raise ValueError("Face model SHA-256 mismatch")
    if not path.exists():
        path.write_bytes(data)
    return data

def remove_capture_file(path):
    # A short-lived Windows read lock must not prevent release of the camera.
    for _ in range(4):
        try:
            path.unlink(missing_ok=True)
            return
        except PermissionError:
            time.sleep(.02)

def blend_values(result):
    if not result.face_blendshapes:
        return None
    scores = {s.category_name:s.score for s in result.face_blendshapes[0]}
    values = [scores.get(key) for key in CHANNELS]
    if any(v is None or not math.isfinite(v) or not 0 <= v <= 1 for v in values):
        return None
    return values

def track(args, dst):
    stop, tmp = dst.with_suffix(".stop"), dst.with_suffix(".tmp")
    vision = mp.tasks.vision
    options = vision.FaceLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_buffer=model(args.model)),
        running_mode=vision.RunningMode.VIDEO, output_face_blendshapes=True, num_faces=1)
    with vision.FaceLandmarker.create_from_options(options) as detector:
        cap = cv2.VideoCapture(args.device if args.camera else str(args.video))
        game = None
        try:
            if not cap.isOpened():
                raise RuntimeError("カメラの使用中のアプリを閉じ、Windows の権限を確認してください。" if args.camera else "動画を開けませんでした。")
            if args.camera:print(f"使用中のカメラ #{args.device} ({cap.getBackendName()})   F8 で停止",flush=True)
            fps = cap.get(cv2.CAP_PROP_FPS) or 30
            fps = min(120, max(1, fps)) if math.isfinite(fps) else 30
            start = time.monotonic()
            old, count, found, previous = -1, 0, 0, None
            last_sample, repeats = None, 0
            while game is None or game.poll() is None:
                if stop.exists():break
                ok, frame = cap.read()
                if not ok:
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
                if stop.exists() or (game is not None and game.poll() is not None):
                    break
                values = blend_values(result)
                if values is not None:
                    # カメラのフリーズ中に同じ表情を保持し続けない。
                    repeats = repeats + 1 if last_sample == values else 1
                    last_sample = values
                    if args.camera and repeats >= 60:
                        if repeats == 60:
                            print("顔の入力が60フレーム変化していません。",flush=True)
                        previous = None
                        remove_capture_file(dst)
                        continue
                    if previous:
                        values = [a*.75+b*.25 for a,b in zip(values, previous)]
                    previous = values
                    try:
                        tmp.write_bytes(struct.pack("<21f", *values))
                        if stop.exists():
                            break
                        tmp.replace(dst)
                    except PermissionError:
                        remove_capture_file(tmp)
                        continue
                    found += 1
                    if found == 1:
                        print("Face detected. Tracking locally.", flush=True)
                        if args.game:
                            game = subprocess.Popen([str(args.game.resolve()), "-WardFace="+str(dst.resolve()),"-WardCaptureActive"])
                else:
                    previous = None
                    last_sample, repeats = None, 0
                    remove_capture_file(dst)
                    if not found and time.monotonic()-start > 20:
                        break
            print(f"Tracked {found}/{count} frames")
            if not found:
                raise RuntimeError("No face detected")
        finally:
            try:
                cap.release()
            finally:
                for path in (dst, tmp, stop):
                    remove_capture_file(path)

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
