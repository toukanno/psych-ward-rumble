"""Math/data and source-contract checks that run without Unreal or generated MetaHuman assets."""
from pathlib import Path
import re, math, unittest, collections
from Benchmark import metrics, resolution
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'Source/Ward'
CPP=(SOURCE/'WardMode.cpp').read_text(encoding='utf8')
OPTIONS=(SOURCE/'Options.inl').read_text(encoding='utf8')
ROWS=[tuple(map(int,match)) for match in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}',(SOURCE/'Profiles.inl').read_text())]

class Graphics(unittest.TestCase):
    def test_profile_rows(self):
        profiles=collections.defaultdict(list)
        for job,section,y,a,b,c,d in ROWS:
            self.assertLess(a,b)
            self.assertLess(c,d)
            profiles[job,section].append(y)
        self.assertEqual(len(profiles),15)
        for ys in profiles.values():
            self.assertEqual(ys,sorted(set(ys)))
        for job in range(3):
            self.assertIn(200,profiles[job,0])
            for section in (3,4):
                self.assertLess(min(profiles[job,section]),905)
                self.assertGreater(max(profiles[job,section]),905)
    def test_rim_positions_uv(self):
        for job,section,y,l,h,bl,bh in ROWS:
            if section or y!=200:continue
            for back in (0,1):
                lo,hi=(bl,bh) if back else (l,h)
                for col in range(26):
                    angle=math.pi*(col/25-.5+back)
                    c,s=math.cos(angle),math.sin(angle)
                    offset=math.pi*((col+25*back)/25-.5)
                    self.assertAlmostEqual(c,math.cos(offset))
                    self.assertAlmostEqual(s,math.sin(offset))
                    sample=(lo+hi)/2+(s if back else -s)*((hi-lo)/2-min(6,(hi-lo)*.32))
                    self.assertTrue(lo<=sample<=hi)
        self.assertIn('WardCollarTint(ID, 200., S)',CPP)
        self.assertIn('WardCollarTint(Portrait, Y, S)',CPP)
    def test_floor_batch_partition(self):
        groups=[[(x,y) for x in range(-16,10) for y in range(-14,14) if abs(x+y)%2==i] for i in (0,1)]
        self.assertEqual([len(a) for a in groups],[364,364])
        self.assertFalse(set(groups[0])&set(groups[1]))
        self.assertIn('UInstancedStaticMeshComponent',CPP)
    def test_options_backward_compatibility(self):
        count=int(re.search(r'Options\[(\d+)\]',(SOURCE/'WardMode.h').read_text()).group(1))
        defaults=[int(x) for x in re.search(r'WardDefaults\[\]=\{([^}]+)\}',OPTIONS).group(1).split(',')]
        maxes=[int(x) for x in re.search(r'OptionMax\[\]=\{([^}]+)\}',OPTIONS).group(1).split(',')]
        labels=re.search(r'OptionNames\[\]=\{([^}]+)\}',OPTIONS).group(1).count('TEXT(')
        self.assertEqual(count,len(defaults))
        self.assertEqual(count,len(maxes))
        self.assertEqual(count,labels)
        self.assertEqual(defaults[:15],[4,3,2,1,3,5,1,0,1,0,0,2,0,0,0])
        self.assertTrue(all(0<=value<=maximum for value,maximum in zip(defaults,maxes)))
        self.assertEqual(defaults[17],0)
    def test_benchmark_metrics(self):
        self.assertEqual(resolution('1280x720'),(1280,720))
        rows=[dict(Width='1280',Height='720',FrameMs='16.6666667',GpuMs='9')]*240
        self.assertEqual(metrics(rows,1280,720),[240,16.667,9.,60.,60.])
        with self.assertRaises(RuntimeError):
            metrics(rows,1920,1080)
        with self.assertRaises(RuntimeError):
            metrics(rows[:-1],1280,720)
        with self.assertRaises(RuntimeError):
            metrics([dict(r,FrameMs='nan') for r in rows],1280,720)

    def test_neck_material_contract(self):
        script=(ROOT/'Tools/Portrait.py').read_text()
        build=(ROOT/'Build.cmd').read_text()
        self.assertIn('WardCollarTexture',script)
        self.assertIn('WardCollarTexture',CPP)
        self.assertIn('M_WardFaceSeamV1_',script)
        self.assertIn('M_WardFaceSeamV1_',build)
        self.assertIn('F.NeckAnchor[N]',CPP)

if __name__=='__main__':
    unittest.main()
