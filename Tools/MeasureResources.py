"""Separate Windows resource probe; never mix its samples with clean FPS benchmarks.

The GPU counters are process-attributed DXGI/WDDM estimates, not total adapter VRAM.
Counter unavailability is recorded explicitly rather than treated as 0 bytes.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PS = r'''
$ErrorActionPreference = 'Stop'
$root = [int]$env:WARD_METRIC_PID
$end = [DateTime]::UtcNow.AddSeconds(240)
while ([DateTime]::UtcNow -lt $end) {
    $all = @(Get-CimInstance Win32_Process)
    $ids = @($root)
    for($level=0;$level -lt 16;$level++){
        $next = @($all | Where-Object { $_.ParentProcessId -in $ids } | ForEach-Object { [int]$_.ProcessId })
        $new = @($next | Where-Object { $_ -notin $ids })
        if($new.Count -eq 0){break}
        $ids += $new
    }
    $processes = @(Get-Process -Id $ids -ErrorAction SilentlyContinue)
    if($processes.Count -eq 0){break}
    $ids = @($processes | ForEach-Object { [int]$_.Id })
    $gpu = 'unavailable'; $dedicated = $null; $shared = $null
    try {
        $gpuRows = @(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory |
            Where-Object { $_.Name -match '^pid_(\d+)_' -and ([int]$Matches[1]) -in $ids })
        if($gpuRows.Count -gt 0) {
            $gpu = 'available'
            $dedicated = [uint64](($gpuRows | Measure-Object DedicatedUsage -Sum).Sum)
            $shared = [uint64](($gpuRows | Measure-Object SharedUsage -Sum).Sum)
        } else {$gpu = 'no-matching-counter'}
    } catch { $gpu = 'unsupported-or-inaccessible' }
    [ordered]@{
        time=[DateTime]::UtcNow.ToString('o'); pids=@($ids);
        residentBytes=[uint64](($processes | Measure-Object WorkingSet64 -Sum).Sum);
        privateBytes=[uint64](($processes | Measure-Object PrivateMemorySize64 -Sum).Sum);
        cpuSeconds=[double](($processes | Measure-Object CPU -Sum).Sum);
        gpuStatus=$gpu; gpuDedicatedBytes=$dedicated; gpuSharedBytes=$shared
    } | ConvertTo-Json -Compress
    Start-Sleep -Milliseconds 250
}
'''

def summarize(rows):
    if not rows:
        raise RuntimeError("No process samples captured")
    gpu = []
    for row in rows:
        if not isinstance(row.get("pids"), list) or not row["pids"] or not all(
                isinstance(x, int) and x > 0 for x in row["pids"]):
            raise RuntimeError("Invalid process IDs")
        for name in ("residentBytes", "privateBytes", "cpuSeconds"):
            value = row[name]
            if not isinstance(value, (int, float)) or not math.isfinite(value) or value < 0:
                raise RuntimeError(f"Invalid metric: {name}")
        if row.get("gpuStatus") == "available":
            for name in ("gpuDedicatedBytes", "gpuSharedBytes"):
                value = row[name]
                if not isinstance(value, int) or value < 0:
                    raise RuntimeError(f"Invalid metric: {name}")
            gpu.append(row)
        elif row.get("gpuDedicatedBytes") is not None or row.get("gpuSharedBytes") is not None:
            raise RuntimeError("Unverified GPU metrics must be null")
    return dict(samples=len(rows), gpuSamples=len(gpu),
                peakResidentBytes=max(r["residentBytes"] for r in rows),
                peakPrivateBytes=max(r["privateBytes"] for r in rows),
                peakObservedCpuSeconds=max(r["cpuSeconds"] for r in rows),
                peakDedicatedBytes=max(r["gpuDedicatedBytes"] for r in gpu) if gpu else None,
                peakSharedBytes=max(r["gpuSharedBytes"] for r in gpu) if gpu else None,
                gpuStatuses=sorted({r["gpuStatus"] for r in rows}),
                note="Samples are approximate; separate resource probe, not clean frame timing.")

def run(exe, out, resolution, quality):
    if os.name != "nt":
        raise RuntimeError("Windows/WDDM and a runnable packaged Ward build are required")
    exe = exe.resolve()
    if not exe.is_file():
        raise FileNotFoundError(exe)
    out = out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    w, h = resolution
    cmd = [str(exe), "-WardBench", "-RenderOffscreen", "-windowed", f"-ResX={w}", f"-ResY={h}",
           "-ForceRes", "-unattended", "-NoSound", f"-UserDir={out}", f"-WardBenchQuality={quality}"]
    with (out/"run.log").open("wb") as runlog, (out/"resource.jsonl").open("wb") as raw, (out/"probe.log").open("wb") as err:
        game = subprocess.Popen(cmd, stdout=runlog, stderr=subprocess.STDOUT)
        monitor = None
        try:
            env = dict(os.environ, WARD_METRIC_PID=str(game.pid))
            monitor = subprocess.Popen(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", PS],
                                       env=env, stdout=raw, stderr=err)
            game.wait(timeout=240)
            if game.returncode:
                raise RuntimeError(f"Game exited with {game.returncode}")
            try:
                monitor.wait(timeout=240)
            except subprocess.TimeoutExpired:
                monitor.terminate()
                monitor.wait(timeout=15)
        finally:
            if monitor is not None and monitor.poll() is None:
                monitor.kill()
                monitor.wait()
            if game.poll() is None:
                game.kill()
                game.wait()
    rows = [json.loads(line) for line in (out/"resource.jsonl").read_text(encoding="utf-8-sig").splitlines() if line.strip()]
    from Benchmark import metrics
    import csv
    with (out/"Saved/Bench.csv").open(encoding="utf-8-sig") as bench:
        metrics(list(csv.DictReader(bench)),w,h)
    if monitor.returncode!=0:
        raise RuntimeError(f"Resource monitor did not complete: {monitor.returncode}")
    report = summarize(rows)
    report.update(width=w, height=h, quality=quality)
    (out/"resources.json").write_text(json.dumps(report,indent=2),encoding="utf8")
    return report

if __name__=="__main__":
    from Benchmark import resolution
    parser=argparse.ArgumentParser()
    parser.add_argument("exe",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--resolution",type=resolution,default=(1920,1080))
    parser.add_argument("--quality",type=int,choices=(0,1,2),default=2)
    args=parser.parse_args()
    print(json.dumps(run(args.exe,args.output,args.resolution,args.quality),indent=2))
