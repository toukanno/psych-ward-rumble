"""Windows only. Preview a local spoken WAV on the player's jaw without a camera or microphone."""
import argparse
from array import array
from math import sqrt
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import wave


def envelope(path):
    # 20ms区間でDC成分を除いた音量を測定。逆相のステレオも左右別に評価する。
    levels = []
    with wave.open(str(path), "rb") as clip:
        channels, width, rate, frames, compression, _ = clip.getparams()
        if (channels not in (1, 2) or width != 2 or compression != "NONE" or not 8000 <= rate <= 48000
                or not 0 < frames <= rate * 120):
            raise ValueError("16bit PCM WAV、1～2ch、8～48kHz、120秒以内の音声を指定してください。")
        step = round(rate * .020)
        for start in range(0, frames, step):
            count = min(step, frames - start)
            pcm = array("h", clip.readframes(count))
            if len(pcm) != channels * count:
                raise ValueError("WAVデータが途中で切れています。")
            if sys.byteorder != "little":
                pcm.byteswap()
            energy = sum(v*v for v in pcm) - sum(sum(pcm[c::channels])**2/count for c in range(channels))
            levels.append(sqrt(max(0, energy)/len(pcm))/32768.)
    # 瞬間的なノイズだけで全体の口の開きが小さくならないようにする。
    reference = max(.085, sorted(levels)[int(.93 * len(levels))])
    curve, jaw = [], 0.
    for rms in levels:
        goal = .56 * min(1., max(0., (rms - .009)/(reference - .009)))**.65
        jaw += (goal - jaw) * (.73 if goal > jaw else .39)
        curve.append(0. if jaw < .005 else jaw)
    return curve, step/rate, frames/rate


def play(path, data, dst, game, sound, clock=time.perf_counter, sleep=time.sleep):
    curve, interval, duration = data
    stop, tmp = dst.with_suffix(".stop"), dst.with_suffix(".tmp")
    if stop.exists() or game.poll() is not None:
        return False
    try:
        sound.PlaySound(str(path), sound.SND_FILENAME | sound.SND_ASYNC | sound.SND_NODEFAULT)
        start = clock()
        while not stop.exists() and game.poll() is None:
            elapsed = clock() - start
            if elapsed >= duration:
                return True
            # 更新が遅れたフレームを後から連続再生しない。
            index = min(len(curve)-1, int(elapsed/interval))
            try:
                tmp.write_bytes(struct.pack("<f", curve[index]))
                tmp.replace(dst)
            except PermissionError:
                pass  # UE側の一時読み取りロック時は次の区間で再試行
            sleep(max(.001, min(duration, (index+1)*interval) - (clock()-start)))
        return False
    finally:
        sound.PlaySound(None, 0)
        for item in (tmp, dst):
            for _ in range(5):
                try:
                    item.unlink(missing_ok=True)
                    break
                except PermissionError:
                    sleep(.02)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("voice", type=Path)
    args = parser.parse_args()
    if sys.platform != "win32" or not args.game.is_file() or args.game.name.lower() != "ward.exe":
        parser.error("Windows版のWard.exeを指定してください。")
    import winsound
    voice = args.voice.resolve()
    data = envelope(voice)
    with tempfile.TemporaryDirectory(prefix="WardFace-") as folder:
        dst = Path(folder)/"current.ward"
        game = subprocess.Popen([str(args.game.resolve()), "-WardFace="+str(dst), "-WardSpeechPreview"])
        while game.poll() is None and not dst.with_suffix(".stop").exists():
            if input("キャラ表示後にEnterで音声を再生、Qでプレビューを終了 > ").strip().lower() == "q":
                break
            if not play(voice, data, dst, game, winsound):
                break


if __name__ == "__main__":
    try:
        main()
    except (EOFError, KeyboardInterrupt):
        pass
    except (OSError, ValueError, wave.Error, RuntimeError) as exc:
        raise SystemExit(str(exc))
