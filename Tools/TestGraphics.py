"""Math/data and source-contract checks that run without Unreal or generated MetaHuman assets."""
from pathlib import Path
import re, math, unittest, collections, shutil, subprocess, tempfile
from Benchmark import metrics, resolution
from WearTexture import generate
from MeasureResources import summarize
from MeshAudit import read_head, audit
import struct
import csv
import CheckNeck
from PIL import Image
from io import BytesIO
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'Source/Ward'
CPP=(SOURCE/'WardMode.cpp').read_text(encoding='utf8')
OPTIONS=(SOURCE/'Options.inl').read_text(encoding='utf8')
ROWS=[tuple(map(int,match)) for match in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}',(SOURCE/'Profiles.inl').read_text(encoding='utf8'))]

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
    def test_neck_full_cast_motion_sweep(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'analytic.csv'
            self.assertLess(CheckNeck.sweep(path),1e-6)
            with path.open(newline='') as stream:
                rows=list(csv.DictReader(stream))
            self.assertEqual(len(rows),126)
            self.assertEqual({(int(r['Profile']),int(r['Uniform']),r['Motion']) for r in rows},
                             {(p,j,m) for p in range(6) for j in range(3) for m in CheckNeck.MOTIONS})
            self.assertTrue(all(0<=float(r['MaxGapCm'])<1e-6 for r in rows))
        self.assertIn("WardSeam::Scale(Job,F.Portrait)",CPP)
        self.assertIn("Undo.RotateVector(F.Neutral[N])",CPP)
        self.assertIn("Undo.RotateVector(F.Normal[N])",CPP)
    def test_rim_positions_uv(self):
        for job,section,y,l,h,bl,bh in ROWS:
            if section or y!=200:continue
            for back in (0,1):
                header=(SOURCE/"WardSeam.h").read_text(encoding="utf8")
                bands=re.findall(r"\{(\d+),(\d+),(\d+)\}",header.split("constexpr Strip Neck")[1].split("};")[0])
                _,lo,hi=map(int,bands[job*2+back])
                for col in range(26):
                    angle=math.pi*(col/25-.5+back)
                    c,s=math.cos(angle),math.sin(angle)
                    offset=math.pi*((col+25*back)/25-.5)
                    self.assertAlmostEqual(c,math.cos(offset))
                    self.assertAlmostEqual(s,math.sin(offset))
                    sample=(lo+hi)/2+(s if back else -s)*(hi-lo)/2
                    self.assertTrue(lo<=sample<=hi)
        self.assertIn('WardCollarTint(ID, 200., S)',CPP)
        self.assertIn('WardCollarTint(Portrait, Y, S)',CPP)
    def test_real_neck_texture_bands(self):
        header=(SOURCE/"WardSeam.h").read_text(encoding="utf8")
        bands=re.findall(r"\{(\d+),(\d+),(\d+)\}",header.split("constexpr Strip Neck")[1].split("};")[0])
        self.assertEqual(len(bands),6)
        for idx,coords in enumerate(bands):
            path=ROOT/"Art"/f"Scan{idx//2}.png"
            if not path.is_file():self.skipTest(f"Original scan missing: {path.name}")
            y,x1,x2=map(int,coords)
            with Image.open(path) as im:
                self.assertEqual(im.size,(1254,1254))
                rgb=im.convert("RGB")
                for x in range(x1,x2+1):
                    r,g,b=rgb.getpixel((x,y))
                    self.assertTrue(r>g and r>b and g>42,(idx,x,y,r,g,b))
        self.assertIn("WardSeam::Sample(F.Job,Back,S",CPP)
        self.assertIn("WardSeam::Sample(Job,Back!=0,S",CPP)
    def test_floor_batch_partition(self):
        groups=[[(x,y) for x in range(-16,10) for y in range(-14,14) if abs(x+y)%2==i] for i in (0,1)]
        self.assertEqual([len(a) for a in groups],[364,364])
        self.assertFalse(set(groups[0])&set(groups[1]))
        self.assertIn('UInstancedStaticMeshComponent',CPP)
    def test_options_backward_compatibility(self):
        count=int(re.search(r'Options\[(\d+)\]',(SOURCE/'WardMode.h').read_text(encoding='utf8')).group(1))
        defaults=[int(x) for x in re.search(r'WardDefaults\[\]=\{([^}]+)\}',OPTIONS).group(1).split(',')]
        maxes=[int(x) for x in re.search(r'OptionMax\[\]=\{([^}]+)\}',OPTIONS).group(1).split(',')]
        labels=re.search(r'OptionNames\[\]=\{([^}]+)\}',OPTIONS).group(1).count('TEXT(')
        self.assertEqual(count,len(defaults))
        self.assertEqual(count,len(maxes))
        self.assertEqual(count,labels)
        self.assertEqual(defaults[:15],[4,3,2,1,3,5,1,0,1,0,0,2,0,0,0])
        self.assertTrue(all(0<=value<=maximum for value,maximum in zip(defaults,maxes)))
        self.assertEqual(defaults[17:], [0,0,0,0])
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

    def test_door_native(self):
        self.native("TestDoor")
    def test_camera_native(self):
        self.native("TestCamera")
    def test_scalp_native(self):
        self.native("TestScalp")
    def test_expression_native(self):
        self.native("TestExpression")
    def test_shoulder_native(self):
        self.native("TestShoulder")
    def test_fabric_native(self):
        self.native("TestFabric")
    def test_apparel_native(self):
        self.native("TestApparel")
    def test_rig_guard_native(self):
        self.native("TestRigGuard")
    def test_seam_native(self):
        self.native("TestSeam")
    def test_secondary_native(self):
        self.native("TestSecondary")
    def test_face_details_native(self):
        self.native("TestFaceDetails")
    def test_pose_curve_native(self):
        self.native("TestPose")
    def native(self,name):
        compiler=shutil.which("c++")
        if not compiler:self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as temp:
            executable=Path(temp)/(name+".exe")
            subprocess.run([compiler,"-std=c++17","-Wall","-Wextra","-Werror",str(ROOT/"Tools"/(name+".cpp")),"-o",str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
    def test_original_wear_texture(self):
        art=generate(48,9041)
        self.assertEqual(art,generate(48,9041))
        self.assertNotEqual(art,generate(48,9042))
        with Image.open(BytesIO(art)) as img:
            self.assertEqual(img.size,(48,48))
            self.assertEqual(img.mode,'RGBA')
            lo,hi=img.getchannel('A').getextrema()
            self.assertLess(lo,hi)
            self.assertLessEqual(hi,43)
    def test_atmospheric_material_contract(self):
        generator=(ROOT/'Tools/Atmosphere.py').read_text(encoding='utf8')
        build=(ROOT/'Build.cmd').read_text(encoding='utf8')
        for key in ('Glass','Droplet','Curtain','Wear'):
            self.assertIn('M_Ward'+key+'V1',generator)
            self.assertIn(key,build)
        self.assertIn('Options[18] && ShoulderView && Mode == 1',CPP)
        self.assertIn('Options[19] && !Options[16]',CPP)
        self.assertIn('Options[20] && !Options[16]',CPP)
    def test_resource_summary_missing_gpu_is_not_zero(self):
        row=dict(pids=[100,101],residentBytes=1000,privateBytes=2000,cpuSeconds=1.5,
                 gpuStatus="unsupported-or-inaccessible",gpuDedicatedBytes=None,gpuSharedBytes=None)
        report=summarize([row])
        self.assertIsNone(report["peakDedicatedBytes"])
        self.assertEqual(report["gpuSamples"],0)
        self.assertEqual(report["peakObservedCpuSeconds"],1.5)
        measured=dict(row,gpuStatus="available",gpuDedicatedBytes=4096,gpuSharedBytes=2048)
        report=summarize([row,measured])
        self.assertEqual(report["peakDedicatedBytes"],4096)
        self.assertEqual(report["peakSharedBytes"],2048)
        self.assertEqual(report["gpuSamples"],1)
        with self.assertRaises(RuntimeError):summarize([])
        with self.assertRaises(RuntimeError):summarize([dict(row,gpuDedicatedBytes=0)])
        with self.assertRaises(RuntimeError):summarize([dict(measured,gpuSharedBytes=-1)])
        with self.assertRaises(RuntimeError):summarize([dict(row,cpuSeconds=float("nan"))])
    def test_mesh_audit_preserves_seam_and_rejects_bad_indices(self):
        points=[(0.,0.,147.),(1.,0.,147.),(0.,1.,147.),(.3,.3,154.)]
        faces=[(0,1,3),(1,2,3),(2,0,3)]
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"Head.bin"
            data=struct.pack("<ii",len(points),len(faces))+b"".join(struct.pack("<fff",*p) for p in points)+b"".join(struct.pack("<iii",*t) for t in faces)
            path.write_bytes(data)
            pts,tris=read_head(path)
            report=audit(pts,tris,[0,1,2])
            self.assertTrue(report["seamMatches"])
            self.assertEqual(report["headTriangles"],3)
            self.assertEqual(report["protectedVertices"],4)
            self.assertFalse(report["geometryModified"])
            path.write_bytes(data[:-4]+struct.pack("<i",99))
            with self.assertRaises(ValueError):read_head(path)
            path.write_bytes(data[:-1])
            with self.assertRaises(ValueError):read_head(path)
    def test_low_torso_native(self):
        self.native("TestTorsoLOD")
        self.assertLess(CPP.index("WardTorsoLOD::Build("),CPP.index("WardFabric::Fit("))
        self.assertLess(CPP.index("F.SelectTorso(Options[15])"),CPP.index("float FacePeriod="))
        self.assertIn("I!=0 && Mode==1 && Options[15]==0",CPP)
        self.assertIn('TEXT("WardFullTorso")',CPP)
        self.assertIn('Width,Height,ReducedTorsos',CPP)
        qa=(SOURCE/"VisualQA.inl").read_text(encoding="utf8")
        self.assertIn("P.ReducedTorso ? 1 : 0",qa)
        self.assertIn("P.TorsoPreview!=P.ReducedTorso",qa)
        self.assertIn("MaxUVPixels,ReducedTorso",qa)
    def test_temporal_lod_and_hand_preview_are_separate(self):
        self.assertIn("WardFaceLOD::Period(F.FaceDetailBand)",CPP)
        self.assertIn("UseDistanceLOD && Mode && I!=0 && Cam",CPP)
        self.assertIn('!Test || FParse::Param(FCommandLine::Get(),TEXT("WardBench"))', CPP)
        self.assertIn('TEXT("WardHandQA")',CPP)
        hand=(SOURCE/"HandQA.inl").read_text(encoding='utf8')
        self.assertIn("Cases=6*Poses*Views",hand)
        self.assertNotIn("People[",hand)
    def test_small_decoration_low_quality_only(self):
        self.assertIn("(A == Room || A == Dividers) && !Glow",CPP)
        self.assertIn("FMath::Max3(Size.X,Size.Y,Size.Z) <= 24.",CPP)
        self.assertIn("SetCullDistance(Options[15]==0?2350.f:0.f)",CPP)
        self.assertIn("SetCastShadow(Options[15]!=0)",CPP)
    def test_facility_mode_is_isolated(self):
        facility=(SOURCE/"FacilityQA.inl").read_text(encoding='utf8')
        self.assertIn('if (FParse::Param(FCommandLine::Get(), TEXT("WardFacilityQA")))', CPP)
        self.assertIn('Scene->SetActorLocation(Origin)',facility)
        self.assertNotIn('BuildBays(',facility)
        self.assertNotIn('WallHit(',facility)
        self.assertIn('Scenes=8, Views=2',facility)
        self.assertIn('DepthOfFieldFocalDistance=float(V::Dist(Eye,V(45,65,80)))',facility)
    def test_skin_scattering_preview_is_opt_in(self):
        preview=(ROOT/"Tools/SkinPreview.py").read_text(encoding='utf8')
        self.assertIn("MSM_SUBSURFACE",preview)
        self.assertIn("MP_SUBSURFACE_COLOR",preview)
        self.assertIn("WardSkinSSSPreview",CPP)
        self.assertIn('TEXT("WardVisualQA")) &&',CPP)
        qa=(SOURCE/"VisualQA.inl").read_text(encoding='utf8')
        self.assertIn("!P.SkinPreviewReady",qa)
        self.assertNotIn("SkinPreview.py",(ROOT/"Build.cmd").read_text(encoding='utf8'))
    def test_neck_material_contract(self):
        script=(ROOT/'Tools/Portrait.py').read_text(encoding='utf8')
        build=(ROOT/'Build.cmd').read_text(encoding='utf8')
        self.assertIn('WardCollarTexture',script)
        self.assertIn('WardCollarTexture',CPP)
        self.assertIn('M_WardFaceSeamV1_',script)
        self.assertIn('M_WardFaceSeamV1_',build)
        self.assertIn('F.NeckAnchor[N]',CPP)

if __name__=='__main__':
    unittest.main()
