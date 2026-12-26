"""Offline release gates. No Unreal processes, sign-in or cloud traffic."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import Release
from PIL import Image, ImageDraw


class Gates(unittest.TestCase):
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
        shots = self.saved / 'Screenshots/Windows'
        shots.mkdir(parents=True)
        (self.saved/'Runtime.txt').write_text('5.9.0 D3D11')
        self.image=Image.effect_noise((400,240),40).convert('RGB')
        for n in (1, 3, 6, 15, 19, 42):
            self.image.save(shots / f'Ward{n}.png')
        self.image.save(shots/'Curtain.png')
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

    @patch.object(Release, 'run')
    def test_incomplete_match(self, runner):
        (self.saved / 'Screenshots/Windows/Ward42.png').write_bytes(b'bad')
        with self.assertRaisesRegex(RuntimeError, 'Bad screenshot'):
            Release.test(self.root, True)


    @patch.object(Release,'run')
    def test_ceiling_with_hud(self,runner):
        cap=Image.new('RGB',(1280,720),'#535452')
        draw=ImageDraw.Draw(cap)
        draw.rectangle((380,0,890,72),fill='navy')
        draw.text((540,30),'Patient 0    89    0 Staff',fill='white')
        for x in [150,400,700,980]:
            draw.rectangle((x,310,x+80,320),fill='cyan')
        cap.save(self.saved/'Screenshots/Windows/Ward6.png')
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
            self.assertIn('-'+rhi,cmd)
            self.assertIn('-UserDir='+str(result.parent),cmd)
            self.assertEqual(sum(str(arg).startswith('-d3d') for arg in cmd),1)

    @patch.object(Release,'run')
    def test_wrong_runtime(self,runner):
        for runtime in ['5.8.4 D3D11','5.9.0 D3D12','5.9.0 Null']:
            (self.saved/'Runtime.txt').write_text(runtime)
            with self.assertRaisesRegex(RuntimeError,'Unexpected runtime'):
                Release.test(self.root,True)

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
            with self.assertRaises(OSError):Release.verify_and_archive(self.root,'game',True)
        self.assertEqual(old.read_bytes(),b'previous')

if __name__ == '__main__':
    unittest.main()
