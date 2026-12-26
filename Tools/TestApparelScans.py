"""実際の三着のスキャンを読み、靴底の表裏の追加UVが背景色を含まないか確認する。"""
from pathlib import Path
import re
import statistics
import unittest
from PIL import Image
import ScanAudit

ROOT=Path(__file__).resolve().parents[1]

class ApparelScans(unittest.TestCase):
    def test_patient_fabric_coverage(self):
        path=ROOT/'Art/Scan0.png'
        if not path.is_file():self.skipTest('Original Scan0 unavailable')
        source=ROOT/'Source/Ward'
        rows=ScanAudit.profiles(source/'Profiles.inl')
        pads=ScanAudit.pads(source/'WardScan.h',rows)
        spans={y:(lo,hi) for _,y,lo,hi in ScanAudit.intervals(rows[0,0],False,0,0,pads)}
        with Image.open(path) as image:
            rgb=image.convert('RGB')
            def patch(x0,x1,y0,y1):
                values=[]
                for y in range(y0,y1):
                    lo,hi=spans[y]
                    self.assertLessEqual(lo,x0+.5)
                    self.assertGreaterEqual(hi,x1-.5)
                    for x in range(x0,x1):
                        color=rgb.getpixel((x,y))
                        self.assertFalse(ScanAudit.magenta(color))
                        values.append(sum(color)/3.)
                return values
            # 原画の縦縞、脇のしわ、胸ポケットの縁。実ゲームの鮮明さは別途確認。
            for box in ((242,330,295,348),(245,315,420,465),(378,436,323,336)):
                self.assertGreater(statistics.pstdev(patch(*box)),10.)
            # 写真にあるボタン4個が前面UVに収まり、近傍の生地と区別できるか。
            for y in (298,369,442,514):
                button=statistics.mean(patch(347,354,y-3,y+4))
                fabric=statistics.mean(patch(357,364,y-3,y+4))
                self.assertGreater(button-fabric,50.)

    def test_shoe_sources(self):
        scans=[ROOT/f'Art/Scan{i}.png' for i in range(3)]
        if not all(p.is_file() for p in scans): self.skipTest('Original Scan0/1/2 unavailable')
        source=ROOT/'Source/Ward'
        rows=ScanAudit.profiles(source/'Profiles.inl')
        text=(source/'WardApparel.h').read_text(encoding='utf8').split('constexpr SoleBand Sole',1)[1].split('};',1)[0]
        soles=[tuple(map(int,line)) for line in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+)\}',text)]
        self.assertEqual(len(soles),12)
        for job,path in enumerate(scans):
            with Image.open(path) as image:
                rgb=image.convert('RGB')
                self.assertEqual(image.size,(1254,1254))
                for foot in (0,1):
                    first=(2*job+foot)*2
                    group=[rows[job,3+foot][-1],*soles[first:first+2]]
                    self.assertLess(group[0][0],group[1][0])
                    self.assertLess(group[1][0],group[2][0])
                    corrections={}
                    if job==2:
                        corrections[job,3+foot,group[1][0],1]=(4,0) if foot else (0,4)
                    for back in (False,True):
                        spans=list(ScanAudit.intervals(group,back,job,3+foot,corrections))
                        for mode,y,lo,hi in ScanAudit.filtered(spans):
                            _,hits=ScanAudit.count_interval(rgb.load(),y,lo,hi)
                            self.assertFalse(hits,(job,foot,back,mode,y,hits))
if __name__=='__main__':
    unittest.main()
