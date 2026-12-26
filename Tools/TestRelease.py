"""Offline release gates. No Unreal processes, sign-in or cloud traffic."""
import tempfile
import io
import re
import json
import unittest
from functools import cache
from pathlib import Path
from unittest.mock import patch
import Release
from PIL import Image, ImageDraw

FIXTURE_SIZE = (320, 180)


@cache
def gameplay_frame(index):
    # 時刻ごとに異なる模擬画面を一度だけ生成。カメラ判定用に中央にも明暗を置く。
    image = Image.new('L', FIXTURE_SIZE, 30 + index)
    draw = ImageDraw.Draw(image)
    for x in range(0, image.width, 16):
        draw.rectangle((x, 0, x + 7, image.height - 1), fill=190)
    fixture = io.BytesIO()
    image.save(fixture, format='PNG', compress_level=1)
    return fixture.getvalue()


class Gates(unittest.TestCase):
    def test_redirected_windows_console(self):
        with io.TextIOWrapper(io.BytesIO(), encoding="cp1252") as output:
            with patch("sys.stdout", output):
                Release.status("UE 5.9 の事前確認")
            self.assertIn(b"UE 5.9", output.buffer.getvalue())
        self.assertIn("の事前確認", Release.STATUS.read_text(encoding="utf-8"))

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        status=patch.object(Release,'STATUS',self.root/'Status.txt')
        status.start();self.addCleanup(status.stop)
        self.assets = [self.root / f'actor{n}.uasset' for n in range(6)]
        for n, asset in enumerate(self.assets):
            asset.write_bytes(f'WardCast{n}_Head'.encode())
        self.win = self.root / 'Windows'
        self.win.mkdir()
        for file in ['Ward.exe', 'FaceTrack.py', 'FaceCapture.cmd']:
            (self.win / file).touch()
        self.saved=self.root/'Test/Saved'
        stale=patch.object(Release,'require_fresh')
        stale.start();self.addCleanup(stale.stop)
        self.stale=stale
        size = patch.object(Release, 'GAMEPLAY_SIZE', FIXTURE_SIZE)
        size.start()
        self.addCleanup(size.stop)
        shots = self.saved / 'Screenshots/Windows'
        shots.mkdir(parents=True)
        (self.saved/'Runtime.txt').write_text('5.9.0 D3D11')
        for index, name in enumerate(Release.GAMEPLAY_SHOTS):
            (shots / f'{name}.png').write_bytes(gameplay_frame(index))
        (self.saved/'Cases.txt').write_text(''.join(f'{k}=1\n' for k in Release.REQUIRED))
        for n in range(6):
            self.write(n, 1, .25)

        self.rim=self.saved/'NeckRim.csv'
        self.rim.write_text('Style,Motion,UniqueRim,PeakGapCm,Frame,NormalError\n'+
            ''.join(f'{n},{motion},50,0,3,0\n' for n in range(6)
                    for motion in ('turn','lookUp','nod','run','throw','cart','hurt')))
        self.delta=self.saved/'ExpressionDelta.csv'
        self.delta.write_text('Style,Expression,ChangedVertices,PeakDeltaCm\n'+
            ''.join(f'{n},{name},123,0.25\n' for n in range(6) for name in ('Smile','Jaw')))

    @patch.object(Release,'run')
    def test_neck(self,runner):
        valid=self.rim.read_text()
        for bad in ('','0,turn,50,0,3,0\n','5,hurt,49,0,3,0\n','5,hurt,50,nan,3,0\n','5,hurt,50,0,3,.1\n'):
            self.rim.write_text(valid.replace('5,hurt,50,0,3,0\n',bad))
            with self.assertRaises(RuntimeError):
                Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_expression_delta(self,runner):
        valid=self.delta.read_text()
        for replacement in ('','5,Smile,123,0.25\n','5,Jaw,0,0.25\n','5,Jaw,123,nan\n'):
            self.delta.write_text(valid.replace('5,Jaw,123,0.25\n',replacement))
            with self.assertRaises(RuntimeError):
                Release.test(self.root,True)

    def write(self, n, individual, peak):
        (self.saved / f'RigTest{n}.txt').write_text(
            f'Individual={individual} Mapped=870 Controls=263 Capture=0 PeakCm={peak} Style={n} Shapes=737 MorphCm=0.04')

    def test_swapped_headers(self):
        with patch.object(Release,'HEADS',self.assets):
            a,b=self.assets[2],self.assets[5]
            data=a.read_bytes()
            a.write_bytes(b.read_bytes())
            b.write_bytes(data)
            with self.assertRaisesRegex(RuntimeError,'人物番号'):Release.check_heads()
            a.write_bytes(data)
            b.write_bytes(b'broken')
            with self.assertRaisesRegex(RuntimeError,'人物番号'):Release.check_heads()

    def test_distinct_assets(self):
        with patch.object(Release, 'HEADS', self.assets):
            Release.check_heads()
            self.assets[4].write_bytes(self.assets[0].read_bytes())
            with self.assertRaisesRegex(RuntimeError, 'Duplicate'):
                Release.check_heads()
            self.assets[4].write_bytes(b'')
            with self.assertRaisesRegex(RuntimeError, 'Missing'):
                Release.check_heads()

    @patch.object(Release,'run')
    def test_fallback_and_motion(self, runner):
        self.assertEqual(len(Release.test(self.root, True)), 6)
        self.write(3, 0, .25)
        with self.assertRaisesRegex(RuntimeError, 'Invalid rig 3'):
            Release.test(self.root, True)
        self.assertEqual(len(Release.test(self.root, False)), 6)
        for bad in (0, -1, 'nan', 'inf'):
            self.write(3, 1, bad)
            with self.assertRaisesRegex(RuntimeError, 'Invalid rig 3'):
                Release.test(self.root, True)

    @patch.object(Release, 'run')
    def test_missing_curtain(self, runner):
        (self.saved / 'Screenshots/Windows/Curtain.png').unlink()
        with self.assertRaises(FileNotFoundError):
            Release.test(self.root, True)

    def test_each_comic_frame_is_required(self):
        for name in Release.COMIC_SHOTS:
            with self.subTest(name=name):
                path = self.saved / 'Screenshots/Windows' / f'{name}.png'
                original = path.read_bytes()
                path.unlink()
                with self.assertRaisesRegex(FileNotFoundError, name):
                    Release.gameplay_manifest(self.saved)
                path.write_bytes(original)

    @patch.object(Release, 'run')
    def test_incomplete_match(self, runner):
        (self.saved / 'Screenshots/Windows/Ward42.png').write_bytes(b'bad')
        with self.assertRaisesRegex(RuntimeError, 'Bad screenshot'):
            Release.test(self.root, True)

    def test_rejects_blank_or_wrong_size_outside_camera_samples(self):
        for name, size, message in [('Ward4', FIXTURE_SIZE, 'Blank'), ('Curtain', (640, 360), 'Bad')]:
            with self.subTest(name=name):
                path = self.saved / 'Screenshots/Windows' / f'{name}.png'
                original = path.read_bytes()
                Image.new('RGB', size, 'black').save(path)
                with self.assertRaisesRegex(RuntimeError, f'{message} screenshot {name}'):
                    Release.gameplay_manifest(self.saved)
                path.write_bytes(original)

    def test_ui_accepts_sparse_text_but_rejects_reencoded_duplicates(self):
        shots = self.saved / 'Screenshots/Windows'
        menu = Image.new('RGB', FIXTURE_SIZE, 'navy')
        ImageDraw.Draw(menu).text((25, 15), 'Settings   Volume: 80%', fill='white')
        menu.save(shots / 'Settings.png')
        self.assertEqual(Release.gameplay_manifest(self.saved)['count'], len(Release.GAMEPLAY_SHOTS))
        menu.convert('RGBA').save(shots / 'Keys.png', compress_level=1)
        with self.assertRaisesRegex(RuntimeError, 'Duplicate.*Settings and Keys'):
            Release.gameplay_manifest(self.saved)

    def test_rejects_undecodable_pixels_even_with_valid_png_crc(self):
        import zlib
        path = self.saved / 'Screenshots/Windows/Ward4.png'
        data = bytearray(path.read_bytes())
        chunk = data.index(b'IDAT')
        end = chunk + 4 + int.from_bytes(data[chunk - 4:chunk], 'big')
        data[chunk + 4] = 0  # 壊れた圧縮データに合わせてCRCだけを再計算する。
        data[end:end + 4] = zlib.crc32(data[chunk:end]).to_bytes(4, 'big')
        path.write_bytes(data)
        with Image.open(path) as png:
            png.verify()
        with self.assertRaisesRegex(RuntimeError, 'Bad screenshot Ward4'):
            Release.gameplay_manifest(self.saved)

    @patch.object(Release,'run')
    def test_ceiling_with_hud(self,runner):
        cap=Image.new('RGB',(1280,720),'#535452')
        draw=ImageDraw.Draw(cap)
        draw.rectangle((380,0,890,72),fill='navy')
        draw.text((540,30),'Patient 0    89    0 Staff',fill='white')
        for x in [150,400,700,980]:
            draw.rectangle((x,310,x+80,320),fill='cyan')
        cap.resize(FIXTURE_SIZE).save(self.saved/'Screenshots/Windows/Ward6.png')
        with self.assertRaisesRegex(RuntimeError,'Obstructed'):
            Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_identity(self,runner):
        file=self.saved/'RigTest5.txt'
        file.write_bytes((self.saved/'RigTest1.txt').read_bytes())
        with self.assertRaisesRegex(RuntimeError,'Invalid rig 5'):
            Release.test(self.root,True)
        file.unlink()
        with self.assertRaises(FileNotFoundError):
            Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_morph(self,runner):
        file=self.saved/'RigTest5.txt'
        old=file.read_text()
        for value in ('Shapes=0','MorphCm=0','MorphCm=nan'):
            file.write_text(old+' '+value)
            with self.assertRaisesRegex(RuntimeError,'Invalid rig 5'):
                Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_bad_gameplay(self,runner):
        with (self.saved/'Cases.txt').open('a') as f:f.write('Broken=0')
        with self.assertRaisesRegex(RuntimeError,'assertions'):
            Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_separate_graphics_backends(self,runner):
        import shutil
        for rhi in ['d3d11','d3d12']:
            result=self.root/('Test-'+rhi)/'Saved'
            shutil.copytree(self.saved,result)
            (result/'Runtime.txt').write_text('5.9.0 '+rhi.upper())
            self.assertEqual(len(Release.test(self.root,True,rhi)),6)
            cmd=runner.call_args.args[1]
            self.assertIn('-ForceRes', cmd)
            self.assertIn(f'-ResX={FIXTURE_SIZE[0]}', cmd)
            self.assertIn(f'-ResY={FIXTURE_SIZE[1]}', cmd)
            self.assertIn('-'+rhi,cmd)
            self.assertIn('-UserDir='+str(result.parent),cmd)
            self.assertEqual(sum(str(arg).startswith('-d3d') for arg in cmd),1)

    @patch.object(Release,'run')
    def test_wrong_runtime(self,runner):
        for runtime in ['5.8.4 D3D11','5.9.0 D3D12','5.9.0 Null']:
            (self.saved/'Runtime.txt').write_text(runtime)
            with self.assertRaisesRegex(RuntimeError,'Unexpected runtime'):
                Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_duplicate_game_assertion(self,runner):
        with (self.saved/'Cases.txt').open('a') as f:
            f.write('Knees=1\n')
        with self.assertRaisesRegex(RuntimeError,'duplicate'):
            Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_local_still_requires_neck_without_individual_dna(self,runner):
        self.delta.unlink()
        self.assertEqual(len(Release.test(self.root,False)),6)
        self.rim.unlink()
        with self.assertRaises(FileNotFoundError):
            Release.test(self.root,False)

    def test_local_stage_callback_precedes_packaging(self):
        from types import SimpleNamespace
        from contextlib import ExitStack
        args=SimpleNamespace(cloud=False,verify_cloud=False,rebuild_cast=False,compare_rhi=False,test_local=False)
        events=[]
        with ExitStack() as patches:
            for name,value in (("UE",None),("LOGS",self.root)):
                patches.enter_context(patch.object(Release,name,value))
            for name,value in (("find_engine",self.root),("read_engine_version",(5,9,1)),("preflight",None),
                               ("test",[]),("capture_graphics",{}),("verify_and_archive",None)):
                patches.enter_context(patch.object(Release,name,return_value=value))
            checks=patches.enter_context(patch.object(Release.AssetAudit,"profile_packages"))
            patches.enter_context(patch.object(Release,"run",side_effect=lambda label,*a,**kw:events.append(label)))
            stage=Release.release(args,on_stage=events.append)
            checks.assert_called_once_with(Release.ROOT)
        self.assertTrue(stage.is_dir())
        self.assertEqual(events,[ "Build Editor","Prepare expressions","Resample expressions",
                                  "CheckNeck geometry",stage,"Package Shipping"])

    def test_reused_profiles_checked_before_packaging(self):
        from types import SimpleNamespace
        from contextlib import ExitStack
        for cloud in (False,True):
            args=SimpleNamespace(cloud=False,verify_cloud=cloud,rebuild_cast=False,compare_rhi=False,test_local=not cloud)
            with ExitStack() as patches:
                for name,value in (("ROOT",self.root),("UE",None),("LOGS",self.root)):
                    patches.enter_context(patch.object(Release,name,value))
                for name,value in (("find_engine",self.root),("read_engine_version",(5,9,1)),
                                   ("preflight",None),("check_heads",None),("status",None)):
                    patches.enter_context(patch.object(Release,name,return_value=value))
                run=patches.enter_context(patch.object(Release,"run"))
                with self.assertRaisesRegex(RuntimeError,"Generated asset missing"):
                    Release.release(args)
                self.assertNotIn("Package Shipping",[call.args[0] for call in run.call_args_list])

    def test_preflight_checks_source_artwork(self):
        from types import SimpleNamespace
        with patch.object(Release.shutil,"disk_usage",return_value=SimpleNamespace(free=6*1024**3)), \
                patch.object(Release,"ROOT",self.root), patch.object(Release.AssetAudit,"DIMENSIONS",{}):
            with self.assertRaisesRegex(FileNotFoundError,"WardMenV1.png"):
                Release.preflight(False)

    def test_visual_gates_use_shipping_executable(self):
        import VisualQA
        def capture(exe, output):
            self.assertEqual(exe,self.win/'Ward.exe')
            return {"screenshots":[{"file":"Screenshots/Windows/probe.png"}]}
        with patch.object(VisualQA,'capture',side_effect=capture), \
             patch.object(VisualQA,'capture_environment',side_effect=capture), \
             patch.object(VisualQA,'capture_pose',side_effect=capture), \
             patch.object(VisualQA,'capture_facility',side_effect=capture), \
             patch.object(VisualQA,'capture_hand',side_effect=capture):
            evidence=Release.capture_graphics(self.root)
        for suite in ('VisualQA','EnvironmentQA','PoseQA','FacilityQA','HandQA'):
            self.assertIn(suite+'/manifest.json',evidence)
            self.assertIn(suite+'/Saved/'+suite+'Complete.txt',evidence)
            self.assertIn(suite+'/Saved/Screenshots/Windows/probe.png',evidence)
        self.assertIn('VisualQA/Saved/VisualSeam.csv',evidence)

    def test_wardtest_is_checked_by_packaging(self):
        source=(Release.ROOT/'Source/Ward/QA.inl').read_text(encoding='utf8')
        names=set(re.findall(r'Check\(TEXT\("([^"]+)"',source))
        self.assertIn('UniqueSlotRole%d',source)
        names.update(f'UniqueSlotRole{i}' for i in range(3))
        self.assertEqual(Release.REQUIRED,names)
        for output in ('Runtime.txt','NeckRim.csv','ExpressionDelta.csv','ReplayTrace.txt'):
            self.assertIn(output,source)

    def test_stale(self):
        self.stale.stop()
        with self.assertRaisesRegex(RuntimeError,'以前'):
            Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_cases(self,runner):
        for key in Release.REQUIRED:
            (self.saved/'Cases.txt').write_text(''.join(f'{k}=1\n' for k in Release.REQUIRED-{key}))
            with self.assertRaisesRegex(RuntimeError,'assertions'):
                Release.test(self.root,True)

    @patch.object(Release,'run')
    def test_match_failures(self,runner):
        path=self.saved/'Cases.txt'
        valid=path.read_text()
        for key in ('MatchLabel','Timeout','FinalFrame','KnockWin','FrozenScore','Draw','NeckRim'):
            with self.subTest(key=key):
                path.write_text(valid.replace(key+'=1',key+'=0'))
                with self.assertRaisesRegex(RuntimeError,'assertions'):
                    Release.test(self.root,True)
        path.write_text(valid)
        self.assertEqual(len(Release.test(self.root,True)),6)

    def test_interrupted_preflight(self):
        from types import SimpleNamespace
        old=self.root/'game.zip'
        old.write_bytes(b'good')
        with patch.object(Release,'UE',self.root),patch.object(Release.shutil,'disk_usage') as space:
            space.return_value=SimpleNamespace(free=5*1024**3-1)
            with self.assertRaisesRegex(RuntimeError,'GiB'):Release.preflight(True)
            space.return_value=SimpleNamespace(free=5*1024**3)
            root=self.root/'Plugins/MetaHuman/MetaHumanCharacter/Content/Optional'
            for name in ('Body','Grooms','Presets','BodyTextures','TextureSynthesis'):
                directory=root/name
                directory.mkdir(parents=True)
                item=directory/{'Body':'test.dna','TextureSynthesis':'test.ar'}.get(name,'test.uasset')
                item.touch()
                with self.assertRaisesRegex(RuntimeError,name):Release.preflight(True)
                item.write_bytes(b'data')
            Release.preflight(True)
            self.assertEqual(old.read_bytes(),b'good')

    def test_concurrent_release_and_recovery(self):
        lock=self.root/'build.lock'
        with self.assertRaisesRegex(ValueError,'interrupted'):
            with Release.build_lock(lock):
                with self.assertRaisesRegex(RuntimeError,'二重起動'):
                    with Release.build_lock(lock):self.fail()
                raise ValueError('interrupted')
        with Release.build_lock(lock):pass

    def test_japanese_errors(self):
        log=self.root/'fake.log'
        for reason in ('invalid_grant','expired token','HTTP 401','invalid_token'):
            log.write_text(reason)
            self.assertIn('再ログイン',Release.failure_reason('AutoRig',log))
        log.write_text('No rig with blendshapes returned')
        self.assertIn('生成',Release.failure_reason('AutoRig',log))
        self.assertIn('配布版',Release.failure_reason('Package Shipping',log))
        self.assertIn('起動テスト',Release.phase('Test-d3d12 Windows build'))

    def test_space(self):
        from types import SimpleNamespace
        with patch.object(Release.shutil,'disk_usage',return_value=SimpleNamespace(free=10)):
            with self.assertRaisesRegex(RuntimeError,'GiB'):Release.preflight(False)
        with patch.object(Release,'UE',self.root):
            with self.assertRaisesRegex(RuntimeError,'Core Data'):Release.preflight(True)

    @patch.object(Release,'test',return_value=[])
    def test_archive_interrupted(self,runner):
        target=self.root/'dist';target.mkdir()
        old=target/'game.zip';old.write_bytes(b'previous')
        with patch.object(Release,'DIST',target),patch.object(Release.zipfile.ZipFile,'write',side_effect=OSError('full')):
            with self.assertRaises(OSError):Release.verify_and_archive(self.root,'game',True,(5,9,0))
        self.assertEqual(old.read_bytes(),b'previous')

    @patch.object(Release,'test',return_value=[])
    def test_ue59_archive_keeps_ue58_and_records_engine(self,runner):
        target=self.root/'dist';target.mkdir()
        old=target/'Ward03-Local.zip';old.write_bytes(b'previous 5.8')
        self.assertEqual(Release.archive_name((5,8,3),False),'Ward03-Local')
        name=Release.archive_name((5,9,1),False)
        with patch.object(Release,'DIST',target):
            Release.verify_and_archive(self.root,name,False,(5,9,1))
        self.assertEqual(old.read_bytes(),b'previous 5.8')
        self.assertTrue((target/(name+'.zip')).is_file())
        self.assertEqual(json.loads((target/(name+'.json')).read_text())['engineVersion'],'5.9.1')

if __name__ == '__main__':
    unittest.main()
