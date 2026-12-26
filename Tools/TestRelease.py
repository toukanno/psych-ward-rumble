"""Offline release gates. No Unreal processes, sign-in or cloud traffic."""
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import call, patch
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
            asset.write_bytes(bytes([n]))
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
        self.image=Image.effect_noise((400,240),40).convert('RGB')
        for n in (1,3,4,6,7,8,9,12,13,14,15,16,19,22,24,25,42):
            self.image.save(shots / f'Ward{n}.png')
        for name in ('Curtain','Settings','Keys'):
            self.image.save(shots/f'{name}.png')
        (self.saved/'Cases.txt').write_text(''.join(f'{k}=1\n' for k in Release.REQUIRED))
        for n in range(6):
            self.write(n, 1, .25)

    def write(self, n, individual, peak):
        (self.saved / f'RigTest{n}.txt').write_text(
            f'Individual={individual} Mapped=870 Controls=263 Capture=0 PeakCm={peak} Style={n} Shapes=737 MorphCm=0.04')

    def test_detail_preview_pairs(self):
        before, after = self.root/'DetailBefore', self.root/'DetailAfter'
        # 1画素の差が表示の丸めでゼロになっても、実画素差を採用する。
        result = dict(visualReviewRequired=True, comparison=[dict(meanAbsoluteError=0.0,identical=False)])
        with patch('VisualQA.capture') as capture, patch('VisualQA.compare', return_value=result) as compare:
            Release.preview_changes(self.root)
            self.assertEqual(capture.call_args_list, [
                call(self.win/'Ward.exe', before, details=True),
                call(self.win/'Ward.exe', after, details=True, face_details=True, secondary=True, socks=True)])
            compare.assert_called_once_with(before/'Saved', after/'Saved', details=True)
        report = json.loads((self.root/'DetailComparison.json').read_text())
        self.assertTrue(report['visualReviewRequired'])
        self.assertEqual(report['mode'], 'preview-flags-same-build')

    def test_detail_preview_no_change(self):
        with patch('VisualQA.capture'), patch('VisualQA.compare', return_value={
                'comparison':[dict(meanAbsoluteError=0.0,identical=True)]}):
            with self.assertRaisesRegex(RuntimeError,'No pixel change'):
                Release.preview_changes(self.root)
        self.assertTrue((self.root/'DetailComparison.json').is_file())

    def test_torso_uses_existing_reference(self):
        before,after=self.root/'VisualQA',self.root/'TorsoQA'
        reference={'torsoPreview':False}
        reduced={'torsoPreview':True}
        report={'mode':'full-vs-reduced-torso','count':180}
        with patch('VisualQA.capture',return_value=reduced) as capture, \
             patch('VisualQA.compare',return_value=report) as compare, \
             patch('VisualQA.verify_manifest') as manifests,patch('VisualQA.verify_torso_report') as verify:
            Release.preview_torso(self.root,reference)
            capture.assert_called_once_with(self.win/'Ward.exe',after,torso_preview=True)
            compare.assert_called_once_with(before/'Saved',after/'Saved',torso_preview=True)
            self.assertEqual(manifests.call_args_list,[call(before,reference,{'torsoPreview':False}),
                                                       call(after,reduced,{'torsoPreview':True})])
            verify.assert_called_once_with(self.root,{'VisualQA':reference,'TorsoQA':reduced})
            self.assertEqual(json.loads((self.root/'TorsoComparison.json').read_text(encoding='utf8')),report)
            verify.side_effect=RuntimeError('Torso comparison mismatch')
            with self.assertRaisesRegex(RuntimeError,'Torso comparison mismatch'):
                Release.preview_torso(self.root,reference)

    def test_throw_and_torso_capture_are_preview_only_and_reported(self):
        from types import SimpleNamespace
        target=self.root/'dist'
        target.mkdir()
        with patch.object(Release,'find_engine',return_value=self.root), patch.object(Release,'UE'), \
             patch.object(Release,'preflight'), patch.object(Release,'run'), patch.object(Release,'test',return_value=[]), \
             patch.object(Release,'DIST',target), patch.object(Release.tempfile,'mkdtemp',return_value=str(self.root)), \
             patch.object(Release,'preview_changes') as preview, patch.object(Release,'preview_torso') as torso, \
             patch('VisualQA.capture') as capture, \
             patch('VisualQA.capture_environment'), patch('VisualQA.capture_pose'), patch('VisualQA.capture_door'), \
             patch('VisualQA.capture_facility'), patch('VisualQA.capture_hand'):
            args=SimpleNamespace(cloud=False,verify_cloud=False,test_local=True,graphics_preview=False,stage_receipt=None)
            Release.release(args)
            capture.assert_called_once_with(self.win/'Ward.exe',self.root/'VisualQA')
            preview.assert_not_called()
            torso.assert_not_called()
            summary=target/'Ward03-Local.json'
            self.assertIsNone(json.loads(summary.read_text()).get('throwQA'))
            self.assertIsNone(json.loads(summary.read_text())['torsoQA'])
            self.assertIsNone(json.loads(summary.read_text())['torsoComparison'])
            capture.reset_mock()
            manifest=self.root/'ThrowQA/manifest.json'
            manifest.parent.mkdir()
            manifest.write_text('{}')
            torso_manifest=self.root/'TorsoQA/manifest.json'
            torso_manifest.parent.mkdir()
            torso_manifest.write_text('{}')
            comparison=self.root/'TorsoComparison.json'
            comparison.write_text('{}')
            args.graphics_preview=True
            Release.release(args)
            self.assertEqual(capture.call_args_list,[call(self.win/'Ward.exe',self.root/'VisualQA'),
                                                     call(self.win/'Ward.exe',self.root/'ThrowQA',throws=True)])
            preview.assert_called_once_with(self.root)
            torso.assert_called_once_with(self.root,capture.return_value)
            self.assertEqual(json.loads(summary.read_text())['throwQA'],str(manifest))
            self.assertEqual(json.loads(summary.read_text())['torsoQA'],str(torso_manifest))
            self.assertEqual(json.loads(summary.read_text())['torsoComparison'],str(comparison))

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
    def test_retry_cannot_hide_failed_case(self,runner):
        path=self.saved/'Cases.txt'
        path.write_text('DoorBoundary=0\n'+path.read_text())
        with self.assertRaisesRegex(RuntimeError,'assertions'):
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

    def test_space(self):
        from types import SimpleNamespace
        with patch.object(Release.shutil,'disk_usage',return_value=SimpleNamespace(free=10)):
            with self.assertRaisesRegex(RuntimeError,'GiB'):Release.preflight(False)
        # 空き容量とCore Dataの判定を分離。テスト用の小さな一時ボリュームでも再現可能にする。
        with patch.object(Release,'UE',self.root), patch.object(
                Release.shutil,'disk_usage',return_value=SimpleNamespace(free=5*1024**3)):
            Release.preflight(False)
            with self.assertRaisesRegex(RuntimeError,'Core Data'):Release.preflight(True)
            (self.root/'Plugins/MetaHuman/MetaHumanCharacter/Content/Optional').mkdir(parents=True)
            Release.preflight(True)

    @patch.object(Release,'test',return_value=[])
    def test_archive_interrupted(self,runner):
        target=self.root/'dist';target.mkdir()
        old=target/'game.zip';old.write_bytes(b'previous')
        with patch.object(Release,'DIST',target),patch.object(Release.zipfile.ZipFile,'write',side_effect=OSError('full')):
            with self.assertRaises(OSError):Release.verify_and_archive(self.root,'game',True)
        self.assertEqual(old.read_bytes(),b'previous')

if __name__ == '__main__':
    unittest.main()
