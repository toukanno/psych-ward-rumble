"""Compare fixed-step 6-player runs, with optional device-wide NVIDIA VRAM sampling."""
import argparse
from contextlib import contextmanager
import csv
import math
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile
from itertools import product

from EnginePath import project_version

ROOT = Path(__file__).resolve().parents[1]


def resolution(value):
    try:
        w, h = (int(x) for x in value.lower().split('x'))
        if not (320 <= w <= 7680 and 180 <= h <= 4320):
            raise ValueError
        return w, h
    except ValueError as exc:
        raise argparse.ArgumentTypeError('resolution must be WIDTHxHEIGHT, between 320x180 and 7680x4320') from exc


def metrics(rows, w, h):
    if len(rows) != 240 or any((int(r['Width']), int(r['Height'])) != (w, h) for r in rows):
        raise RuntimeError('Wrong frame count or requested resolution was not rendered')
    times = sorted(float(r['FrameMs']) for r in rows)
    raw_gpu = [float(r['GpuMs']) for r in rows]
    if not all(math.isfinite(x) and x > 0 for x in times) or not all(math.isfinite(x) and x >= 0 for x in raw_gpu):
        raise RuntimeError('Invalid frame metrics')
    gpu = [x for x in raw_gpu if x > 0]
    mean = statistics.mean(times)
    tail = times[-max(1, math.ceil(len(times) * .01)):]
    return [len(rows), round(statistics.median(times), 3), statistics.median(gpu) if gpu else '',
            round(1000 / mean, 2), round(1000 / statistics.mean(tail), 2)]


def device_peaks(lines):
    """有効な値だけを集計。使用量はプロセス別でなく、起動中の各GPU全体の値。"""
    devices = {}
    for row in csv.reader(lines):
        try:
            index, used, total = map(int, row)
        except ValueError:
            continue
        if index < 0 or total <= 0 or not 0 <= used <= total:
            continue
        count, peak = devices.get((index, total), (0, 0))
        devices[index, total] = (count + 1, max(used, peak))
    return [[index, count, peak, total] for (index, total), (count, peak) in sorted(devices.items())]


@contextmanager
def monitor_device_memory(executable, path):
    # ドライバに計測機能がなければFPSの測定だけ続ける。
    if not executable:
        yield
        return
    with path.open('wb') as log:
        try:
            process = subprocess.Popen(
                [executable, '--query-gpu=index,memory.used,memory.total',
                 '--format=csv,noheader,nounits', '--loop-ms=500'],
                stdout=log, stderr=subprocess.DEVNULL)
        except OSError:
            yield
            return
        try:
            yield
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def save_csv(dest, fields, records):
    dest.parent.mkdir(parents=True, exist_ok=True)
    with dest.open('w', newline='', encoding='utf-8-sig') as f:
        writer = csv.writer(f)
        writer.writerow(fields)
        writer.writerows(records)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', nargs='?', type=Path)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--resolution', action='append', type=resolution)
    parser.add_argument('--runs', type=int, default=3)
    parser.add_argument('--quality', choices=['low', 'medium', 'high'], action='append')
    parser.add_argument('--gpu-memory', action='store_true',
                        help='Write <output-stem>-DeviceMemory.csv from nvidia-smi when available. '
                             'All processes per GPU including startup. Sampled peaks, 500 ms interval.')
    args = parser.parse_args(argv)
    if not 1 <= args.runs <= 20:
        parser.error('--runs must be 1..20')
    version = project_version()
    output = ROOT / 'Dist' if version == '5.8' else ROOT / 'Dist' / f'UE_{version}'
    exe = args.exe.resolve() if args.exe else output / 'Windows/Ward.exe'
    if not exe.is_file():
        raise FileNotFoundError(exe)
    resolutions = list(dict.fromkeys(args.resolution or [(1920, 1080)]))
    qualities = list(dict.fromkeys(args.quality or ['engine-default']))
    standard = resolutions == [(1920, 1080)] and qualities == ['engine-default'] and args.runs == 3
    dest = args.output or output / ('Groom1080.csv' if standard else 'GraphicsBenchmark.csv')
    parent = ROOT / 'Saved/Release'
    parent.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix='Frames-', dir=parent))
    summary, memory = [], []
    smi = shutil.which('nvidia-smi') if args.gpu_memory else None
    for (w, h), quality, i in product(resolutions, qualities, range(args.runs)):
        for hair in ([1, 0] if i % 2 == 0 else [0, 1]):
            user = folder / f'{w}x{h}-{quality}-run{i}-{hair}'
            cmd = [str(exe), '-WardBench', '-RenderOffscreen', '-windowed', f'-ResX={w}', f'-ResY={h}',
                   '-ForceRes', '-unattended', '-NoSound', f'-UserDir={user}']
            if not hair:
                cmd.append('-WardNoHair')
            if quality != 'engine-default':
                cmd.append(f'-WardBenchQuality={dict(low=0,medium=1,high=2)[quality]}')
            samples = user.with_suffix('.gpu.csv')
            with monitor_device_memory(smi, samples):
                subprocess.run(cmd, check=True, timeout=240)
            with (user / 'Saved/Bench.csv').open(encoding='utf-8-sig') as f:
                rows = list(csv.DictReader(f))
            key = [w, h, quality, i + 1, hair]
            item = [*key, *metrics(rows, w, h)]
            summary.append(item)
            if args.gpu_memory:
                peaks = []
                if samples.is_file():
                    with samples.open(encoding='ascii', errors='replace') as stream:
                        peaks = device_peaks(stream)
                if peaks:
                    memory.extend([*key, 'sampled', *peak] for peak in peaks)
                else:
                    memory.append([*key, 'unavailable', '', '', '', ''])
            print(item, flush=True)
    labels = ['Width', 'Height', 'Quality', 'Run', 'Hair']
    save_csv(dest, labels + ['Frames', 'MedianFrameMs', 'MedianGPUMs', 'MeanFPS', 'Low1PctFPS'], summary)
    if args.gpu_memory:
        device_report = dest.with_name(dest.stem + '-DeviceMemory.csv')
        save_csv(device_report, labels + ['Status', 'DeviceIndex', 'Samples', 'DevicePeakUsedMiB', 'DeviceTotalMiB'], memory)
        print(f'Device-wide usage including startup, all processes. Unsupported runs marked unavailable: {device_report}')


if __name__ == '__main__':
    main()
