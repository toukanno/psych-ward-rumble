import tempfile, unittest
from pathlib import Path
from CompareBench import load, compare
import csv
from unittest.mock import patch
import Benchmark
class Compare(unittest.TestCase):
    def test_compare(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/"bench.csv"
            head="Hair,Frames,MedianFrameMs,MeanFPS,Low1PctFPS\n"
            path.write_text(head+"".join(f"{h},240,10,100,60\n" for h in (0,1) for _ in range(3)))
            a=load(path)
            path.write_text(head+"".join(f"{h},240,8,125,75\n" for h in (0,1) for _ in range(3)))
            b=load(path)
            self.assertEqual(len(compare(a,b)),6)
            self.assertAlmostEqual(compare(a,b)[0][-1],-20)
            self.assertAlmostEqual(compare(a,b)[1][-1],25)
            path.write_text(head+"0,240,0,100,60\n")
            with self.assertRaises(ValueError):load(path)
    def test_memory_peak_per_device(self):
        rows = ['0, 1000, 8192', '1, 3200, 4096', '0, 2048, 8192', '0, N/A, 8192',
                '-1, 100, 256', '1, 6800, 4096', '0, -1, 8192', 'truncated']
        self.assertEqual(Benchmark.device_peaks(rows), [[0, 2, 2048, 8192], [1, 1, 3200, 4096]])
        self.assertEqual(Benchmark.device_peaks(['No devices were found']), [])

    def test_memory_monitor_cleanup_on_game_failure(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(Benchmark.subprocess, 'Popen') as spawn:
            process=spawn.return_value
            process.poll.return_value=None
            with self.assertRaisesRegex(RuntimeError, 'failed'):
                with Benchmark.monitor_device_memory('nvidia-smi', Path(tmp)/'sample.csv'):
                    raise RuntimeError('failed')
            process.terminate.assert_called_once()
            process.wait.assert_called_once()

    def test_benchmark_cli_and_unsupported_memory(self):
        def fixture(cmd, **unused):
            saved=Path(next(c for c in cmd if c.startswith('-UserDir=')).split('=',1)[1])/'Saved'
            saved.mkdir(parents=True)
            (saved/'Bench.csv').write_text('Width,Height,FrameMs,GpuMs\n'+'1920,1080,10,5\n'*240)
        with tempfile.TemporaryDirectory() as tmp, patch.object(Benchmark,'ROOT',Path(tmp)), \
            patch.object(Benchmark.shutil,'which',return_value=None), \
            patch.object(Benchmark.subprocess,'run',side_effect=fixture) as runner:
            exe=Path(tmp)/'Dist/UE_5.9/Windows/Ward.exe'
            exe.parent.mkdir(parents=True)
            exe.touch()
            dest=Path(tmp)/'custom/summary.csv'
            Benchmark.main(['--output',str(dest),'--gpu-memory'])
            self.assertEqual(runner.call_count,6)
            self.assertEqual(runner.call_args.args[0][0],str(exe))
            self.assertEqual(load(dest), {0:(10.,100.,100.),1:(10.,100.,100.)})
            with (dest.parent/'summary-DeviceMemory.csv').open(encoding='utf-8-sig') as f:
                rows=list(csv.DictReader(f))
            self.assertEqual(len(rows),6)
            self.assertTrue(all(r['Status']=='unavailable' and r['DevicePeakUsedMiB']=='' for r in rows))

if __name__=="__main__":unittest.main()
