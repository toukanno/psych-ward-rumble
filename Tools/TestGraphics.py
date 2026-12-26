"""Math/data and source-contract checks that run without Unreal or generated MetaHuman assets."""
from pathlib import Path
import re, math, unittest, collections, shutil, subprocess, tempfile
import runpy
from unittest.mock import MagicMock, patch
from Benchmark import metrics, resolution
from MeasureResources import summarize
from WearTexture import generate
from MeshAudit import read_head, audit
import struct
from PIL import Image
from io import BytesIO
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
        rules=(SOURCE/'SettingsRules.h').read_text(encoding='utf8')
        defaults=[int(x) for x in re.search(r'Defaults\[Count\] = \{([^}]+)\}',rules).group(1).split(',')]
        maxes=[int(x) for x in re.search(r'Limits\[Count\] = \{([^}]+)\}',rules).group(1).split(',')]
        labels=re.search(r'OptionNames\[\]=\{([^}]+)\}',OPTIONS).group(1).count('TEXT(')
        self.assertEqual(count,len(defaults))
        self.assertEqual(count,len(maxes))
        self.assertEqual(count,labels)
        self.assertEqual(defaults[:15],[4,3,2,1,3,5,1,0,1,0,0,2,0,0,0])
        self.assertTrue(all(0<=value<=maximum for value,maximum in zip(defaults,maxes)))
        self.assertEqual(defaults[15:], [1,0,0,2,0,0,0,0,0])
        self.assertEqual(maxes[15:], [2,2,1,2,1,3,1,1,1])
        self.assertIn('NightShift-v2.ini',OPTIONS)
        self.assertIn('NightShift-v1.ini',OPTIONS)
        self.assertIn('WardLegacyGraphics',OPTIONS)
        self.assertIn('Options[18]=BenchQuality',OPTIONS)
        self.assertIn('Cinematic && Options[18]==2',OPTIONS)
        self.assertIn('Post.bOverride_DepthOfFieldFocalDistance=UseFocus',OPTIONS)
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

    def test_pose_curve_native(self):
        compiler=shutil.which("c++") or shutil.which("g++") or shutil.which("clang++") or shutil.which("cl")
        if not compiler:self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as temp:
            executable=Path(temp)/"pose-test.exe"
            source=str(ROOT/"Tools/TestPose.cpp")
            if Path(compiler).stem.lower()=="cl":
                args=["/std:c++17","/EHsc","/utf-8",source,f"/Fe:{executable}"]
            else:
                args=["-std=c++17",source,"-o",str(executable)]
            subprocess.run([compiler,*args],cwd=temp,check=True)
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
        from VerifyGraphics59 import REAL
        generator=(ROOT/'Tools/Atmosphere.py').read_text(encoding='utf8')
        build=(ROOT/'Build.cmd').read_text()
        scene = re.search(r'set "WARD_SCENE_MATERIALS=([^"]+)"',build).group(1).split()
        self.assertEqual(set(scene), {'M_WardInstancedV1','M_WardGlassV1','M_WardDropletV2',
                                      'M_WardCurtainV1','M_WardWearV1'})
        for phase in build.split("if defined WARD_REFRESH ("):
            self.assertIn("%WARD_SCENE_MATERIALS%", phase)
        for name in scene:
            self.assertIn(name, generator)
            self.assertIn(name, REAL)
        self.assertNotIn("M_WardDropletV1", REAL)
        for name in ('M_WardInstancedV1', 'M_WardDropletV2'):
            self.assertIn(f'/Game/Real/{name}.{name}', CPP)
        self.assertIn('Options[21] && ShoulderView && Mode == 1',CPP)
        self.assertIn('Options[22] && !Options[19]',CPP)
        self.assertIn('Options[23] && !Options[19]',CPP)

    def test_instanced_material_generation(self):
        # 旧版の有無にかかわらず同じシェーダーを用意し、再実行では作り直さない。
        for upgrade in (False, True):
            with self.subTest(upgrade=upgrade):
                editor = MagicMock()
                tools = editor.AssetToolsHelpers.get_asset_tools.return_value
                lib = editor.MaterialEditingLibrary
                usage = editor.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
                assets = {'/Game/M_Ward': object(), '/Game/Real/WardWear': object()}
                if upgrade:
                    assets['/Game/Real/M_WardDropletV1'] = object()
                previous = dict(assets)
                editor.load_asset.side_effect = assets.get
                editor.EditorAssetLibrary.does_asset_exist.side_effect = assets.__contains__

                def create(name, folder, *_):
                    path = folder + '/' + name
                    self.assertNotIn(path, assets)
                    assets[path] = MagicMock(name=name)
                    return assets[path]

                tools.duplicate_asset.side_effect = create
                tools.create_asset.side_effect = create
                with patch.dict("sys.modules", unreal=editor):
                    runpy.run_path(str(ROOT/'Tools/Atmosphere.py'))
                    runpy.run_path(str(ROOT/'Tools/Atmosphere.py'))
                tools.duplicate_asset.assert_called_once_with('M_WardInstancedV1', '/Game/Real',
                                                             previous['/Game/M_Ward'])
                self.assertEqual(lib.set_base_material_usage.call_count, 2)
                for name in ('M_WardInstancedV1', 'M_WardDropletV2'):
                    mat = assets['/Game/Real/' + name]
                    lib.set_base_material_usage.assert_any_call(mat, usage)
                    lib.recompile_material.assert_any_call(mat)
                    editor.EditorAssetLibrary.save_loaded_asset.assert_any_call(mat)
                for path, original in previous.items():
                    self.assertIs(assets[path], original)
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
    def test_temporal_lod_and_hand_preview_are_separate(self):
        self.assertIn("WardFaceLOD::Period(F.FaceDetailBand)",CPP)
        self.assertIn("I != 0 && Mode == 1 && Cam && !Probe",CPP)
        self.assertIn('TEXT("WardHandQA")',CPP)
        hand=(SOURCE/"HandQA.inl").read_text()
        self.assertIn("Cases=6*Poses*Views",hand)
        self.assertNotIn("People[",hand)
    def test_small_decoration_low_quality_only(self):
        self.assertIn("(A == Room || A == Dividers) && !Glow",CPP)
        self.assertIn("FMath::Max3(Size.X,Size.Y,Size.Z) <= 24.",CPP)
        self.assertIn("SetCullDistance(Options[18]==0?2350.f:0.f)",CPP)
        self.assertIn("SetCastShadow(Options[18]!=0)",CPP)
    def test_facility_mode_is_isolated(self):
        facility=(SOURCE/"FacilityQA.inl").read_text()
        self.assertIn('if (FParse::Param(FCommandLine::Get(), TEXT("WardFacilityQA")))', CPP)
        self.assertIn('Scene->SetActorLocation(Origin)',facility)
        self.assertNotIn('BuildBays(',facility)
        self.assertNotIn('WallHit(',facility)
        self.assertIn('Scenes=8, Views=2',facility)
        self.assertIn('DepthOfFieldFocalDistance=float(V::Dist(Eye,V(45,65,80)))',facility)
    def test_skin_scattering_preview_is_opt_in(self):
        preview=(ROOT/"Tools/SkinPreview.py").read_text()
        self.assertIn("MSM_SUBSURFACE",preview)
        self.assertIn("MP_SUBSURFACE_COLOR",preview)
        self.assertIn("WardSkinSSSPreview",CPP)
        self.assertIn('TEXT("WardVisualQA")) &&',CPP)
        qa=(SOURCE/"VisualQA.inl").read_text()
        self.assertIn("!P.SkinPreviewReady",qa)
        self.assertNotIn("SkinPreview.py",(ROOT/"Build.cmd").read_text())
    def test_neck_material_contract(self):
        script=(ROOT/'Tools/Portrait.py').read_text()
        build=(ROOT/'Build.cmd').read_text()
        self.assertIn('WardCollarTexture',script)
        self.assertIn('WardCollarTexture',CPP)
        self.assertIn('M_WardFaceSeamV4_',script)
        self.assertIn('M_WardFaceSeamV4_',build)
        self.assertIn('F.NeckAnchor[N]',CPP)

if __name__=='__main__':
    unittest.main()
