"""Opt-in local face tracking for Ward. Frames stay in memory."""
import argparse, hashlib, math, struct, subprocess, tempfile, time, urllib.request, wave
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

class Dialogue:
    """指定された台詞の音量から顎の開きを求める。音声は再生も転送もしない。"""
    def __init__(self, source):
        self.source = source
        self.rate = source.getframerate()
        self.frames = source.getnframes()
        self.width = source.getsampwidth()
        self.channels = source.getnchannels()
        if (source.getcomptype() != "NONE" or self.width not in (1, 2, 3, 4)
                or self.channels not in (1, 2) or self.rate <= 0 or not self.frames):
            raise RuntimeError("台詞にはモノラルまたはステレオの整数PCM WAVを指定してください。")
        # 破損・途中で切れたデータはカメラを開く前に拒否する。
        source.setpos(self.frames - 1)
        if len(source.readframes(1)) != self.width * self.channels:
            raise RuntimeError("台詞WAVの末尾が欠けています。")

    def jaw(self, seconds):
        if seconds < 0. or seconds >= self.frames / self.rate:
            return None
        # 毎回同じ時刻なら同じ結果。動画のループや検出抜けでも前フレームに依存しない。
        # 直前40msから先10msまでの窓を使用し、異常なヘッダーでも読み出し量を制限する。
        frame = min(self.frames - 1, int(seconds * self.rate))
        start = max(0, frame - min(7680, round(.04 * self.rate)))
        end = min(self.frames, frame + max(1, min(1920, round(.01 * self.rate))))
        self.source.setpos(start)
        data = self.source.readframes(end - start)
        if len(data) != (end - start) * self.width * self.channels:
            raise RuntimeError("台詞WAVを読み込めませんでした。")
        # 左右別々に直流成分を除いてから二乗平均を取る。逆位相でも相殺しない。
        width = self.width
        if width == 3:
            samples = [int.from_bytes(data[i:i+3], "little", signed=True) for i in range(0, len(data), 3)]
        else:
            code = {1: "B", 2: "h", 4: "i"}[width]
            samples = struct.unpack(f"<{len(data)//width}{code}", data)
        power = 0.
        for i in range(self.channels):
            channel = samples[i::self.channels]
            mean = sum(channel) / len(channel)
            power += sum((s - mean)**2 for s in channel) / len(channel)
        rms = math.sqrt(power / self.channels) / (1 << (8 * width - 1))
        # -46dBFS以下は閉口し、-14dBFSで上限。音素や発話内容の推定はしない。
        t = max(0., min(1., (20. * math.log10(max(rms, 1.e-6)) + 46.) / 32.))
        return .80 * t * t * (3. - 2. * t)


def track(args, dst):
    path = getattr(args, "dialogue_wav", None)
    delay = getattr(args, "dialogue_delay", 0.)
    if not math.isfinite(delay) or delay < 0. or (delay and path is None):
        raise RuntimeError("--dialogue-delay は --dialogue-wav と併せて0以上の秒数で指定してください。")
    if path is None:
        return track_faces(args, dst, None, 0.)
    if not Path(path).is_file():
        raise RuntimeError("ローカルの台詞WAVファイルを指定してください。")
    try:
        with wave.open(str(path), "rb") as source:
            return track_faces(args, dst, Dialogue(source), delay)
    except (wave.Error, EOFError) as exc:
        raise RuntimeError("台詞には整数PCM WAVを指定してください。") from exc


def track_faces(args, dst, dialogue, delay):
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
            fps = min(120, max(1, cap.get(cv2.CAP_PROP_FPS) or 30))
            start = time.monotonic()
            old, count, found, previous = -1, 0, 0, None
            clip_frame, first_face = 0, None
            while game is None or game.poll() is None:
                if dst.with_suffix(".stop").exists():break
                ok, frame = cap.read()
                if not ok:
                    if args.camera or args.once or not found:
                        break
                    previous = None
                    clip_frame = 0
                    cap.set(cv2.CAP_PROP_POS_FRAMES, 0)
                    ok, frame = cap.read()
                    if not ok:
                        break
                if not args.camera:
                    time.sleep(max(0, start + count/fps - time.monotonic()))
                stamp = max(old+1, int((time.monotonic()-start)*1000))
                old, count = stamp, count+1
                video_time = clip_frame / fps
                clip_frame += 1
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                result = detector.detect_for_video(mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), stamp)
                if result.face_blendshapes:
                    scores = {s.category_name:s.score for s in result.face_blendshapes[0]}
                    values = [scores[key] for key in CHANNELS]
                    if previous:
                        values = [a*.75+b*.25 for a,b in zip(values, previous)]
                    previous = values
                    if dialogue is not None:
                        # 動画は先頭フレーム、カメラは最初の顔検出を起点とする。
                        if first_face is None:
                            first_face = stamp
                        elapsed = (stamp - first_face) / 1000. if args.camera else video_time
                        # 0.3秒 - 0.2秒の丸め誤差で終了判定が1フレーム遅れるのを防ぐ。
                        jaw = dialogue.jaw(round(elapsed - delay, 9))
                        if jaw is not None:
                            # 平滑化用の履歴は元の表情を保ち、台詞終了時にそのまま復帰する。
                            values = [jaw] + values[1:]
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
    parser.add_argument("--dialogue-wav", type=Path,
                        help="ローカルの台詞PCM WAVの音量で顎だけを動かす。再生なし。")
    parser.add_argument("--dialogue-delay", type=float, default=0.,
                        help="動画の先頭またはカメラの初回顔検出から台詞を始めるまでの秒数")
    parser.add_argument("--model", type=Path, default=Path(__file__).with_name("face.task"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="WardFace-") as folder:
        try:
            track(args, Path(folder)/"current.ward")
        except (RuntimeError,ValueError,OSError,cv2.error) as exc:
            print(str(exc) if isinstance(exc,RuntimeError) else "入力またはモデルを確認してください。",flush=True)
            raise SystemExit(1)
