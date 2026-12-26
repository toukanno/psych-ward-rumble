"""測定条件・集計・異常終了の検査。合成フレームは実機性能の根拠にはしない。"""
import contextlib
import csv
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import Benchmark


def frames(full):
    return [dict(Frame=str(i),Width='1920',Height='1080',FrameMs='20' if full else '16',
                 GpuMs='12' if full else '10',ReducedTorsos='0' if full or i<50 else '5')
            for i in range(45,285)]


class Comparison(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.dist=self.root/'Dist'
        self.exe=self.dist/'Windows/Ward.exe'
        self.exe.parent.mkdir(parents=True)
        self.exe.touch()
        self.calls=[]

    def run_game(self,cmd,check,timeout):
        # 既存の実行経路を通し、UE の起動とファイル出力だけ置き換える。
        self.assertTrue(check)
        self.assertEqual(timeout,240)
        self.assertIn('-WardBench',cmd)
        user=Path(next(arg.split('=',1)[1] for arg in cmd if arg.startswith('-UserDir=')))
        self.calls.append(cmd)
        rows=frames('-WardFullTorso' in cmd)
        if '-WardBenchQuality=0' not in cmd:
            for row in rows:
                del row['ReducedTorsos']
        saved=user/'Saved'
        saved.mkdir(parents=True)
        with (saved/'Bench.csv').open('w',encoding='utf-8-sig',newline='') as out:
            writer=csv.DictWriter(out,fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)

    def invoke(self,*args):
        with patch.object(Benchmark,'ROOT',self.root),patch.object(sys,'argv',['bench',*args]), \
             patch.object(Benchmark.subprocess,'run',side_effect=self.run_game), \
             contextlib.redirect_stdout(io.StringIO()),contextlib.redirect_stderr(io.StringIO()):
            Benchmark.main()

    def test_pair_schedule_and_reports(self):
        for legacy in ('Groom1080.csv','GraphicsBenchmark.csv'):
            (self.dist/legacy).write_text('old')
        self.invoke('--compare-torso','--runs','2')
        self.assertEqual(len(self.calls),8)
        for first,second in zip(self.calls[::2],self.calls[1::2]):
            self.assertIn('-WardBenchQuality=0',first)
            self.assertNotEqual('-WardFullTorso' in first,'-WardFullTorso' in second)
            def shared(cmd):
                return [x for x in cmd if x!='-WardFullTorso' and not x.startswith('-UserDir=')]
            self.assertEqual(shared(first),shared(second))
        output=self.dist/'TorsoBenchmark.csv'
        with output.open(encoding='utf-8-sig') as f:
            rows=list(csv.DictReader(f))
        self.assertEqual([(r['Hair'],r['First']) for r in rows],
                         [('1','full'),('0','reduced'),('0','full'),('1','reduced')])
        files={Path(r[k]) for r in rows for k in ('FullCSV','ReducedCSV')}
        self.assertEqual(len(files),8)
        self.assertTrue(all(p.is_file() for p in files))
        self.assertTrue(all(float(r['DeltaMeanFPS'])==12.5 for r in rows))
        retained=next(self.root.glob('Saved/Release/Frames-*/TorsoBenchmark.csv'))
        self.assertEqual(retained.read_bytes(),output.read_bytes())
        for legacy in ('Groom1080.csv','GraphicsBenchmark.csv'):
            self.assertEqual((self.dist/legacy).read_text(),'old')

    def test_quality_and_legacy(self):
        with self.assertRaises(SystemExit):
            self.invoke('--compare-torso','--quality','medium')
        self.assertFalse(self.calls)
        self.invoke('--runs','1')
        self.assertEqual(len(self.calls),2)
        self.assertTrue(all('-WardFullTorso' not in cmd for cmd in self.calls))
        self.assertTrue((self.dist/'Groom1080.csv').is_file())
        self.assertFalse((self.dist/'TorsoBenchmark.csv').exists())

    def test_matching_gpu_samples_and_tail(self):
        a,b=frames(True),frames(False)
        for row in a:
            row['GpuMs']='0'
        a[0]['GpuMs']='7'
        b[0]['GpuMs']='5'
        for row in b[:3]:
            row['FrameMs']='40'
        result=Benchmark.paired_metrics(a,b,1920,1080)
        self.assertEqual((result['ReducedFrames'],result['ReducedActorFrames']),(235,1175))
        self.assertEqual((result['PairedGPUFrames'],result['DeltaMedianGPUMs']),(1,-2))
        self.assertEqual((result['ReducedLow1PctFPS'],result['DeltaLow1PctFPS']),(25,-25))
        del b[0]['GpuMs']
        self.assertEqual(Benchmark.paired_metrics(a,b,1920,1080)['DeltaMedianGPUMs'],'')

    def test_missing_or_impossible_evidence(self):
        for key,bad in [('ReducedTorsos','6'),('ReducedTorsos','-1'),('ReducedTorsos','1.2'),
                        ('Frame','45'),('Width','1280'),('GpuMs','nan'),('FrameMs','0')]:
            b=frames(False)
            b[1][key]=bad
            with self.subTest(key=key,bad=bad),self.assertRaises(RuntimeError):
                Benchmark.paired_metrics(frames(True),b,1920,1080)
        for a,b in [(frames(False),frames(False)),(frames(True),frames(True))]:
            with self.assertRaisesRegex(RuntimeError,'ReducedTorsos'):
                Benchmark.paired_metrics(a,b,1920,1080)
        b=frames(False)
        del b[-1]['ReducedTorsos']
        with self.assertRaisesRegex(RuntimeError,'Missing ReducedTorsos'):
            Benchmark.paired_metrics(frames(True),b,1920,1080)

    def test_failed_pair_does_not_replace_last_report(self):
        output=self.dist/'TorsoBenchmark.csv'
        output.write_text('previous')
        with patch.object(Benchmark,'run_frames',return_value=frames(True)),self.assertRaises(RuntimeError):
            self.invoke('--compare-torso','--quality','low','--runs','1')
        self.assertEqual(output.read_text(),'previous')


if __name__=='__main__':
    unittest.main()
