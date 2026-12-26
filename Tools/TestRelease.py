"""Offline release gates. No Unreal processes, sign-in or cloud traffic."""
import tempfile
import json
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
        for n in (1, 3, 6, 15, 19, 42):
            self.image.save(shots / f'Ward{n}.png')
        self.image.save(shots/'Curtain.png')
        (self.saved/'Cases.txt').write_text(''.join(f'{k}=1\n' for k in Release.REQUIRED))
        for n in range(6):
            self.write(n, 1, .25)

    def write(self, n, individual, peak):
        (self.saved / f'RigTest{n}.txt').write_text(
            f'Individual={individual} Mapped=870 Controls=263 Capture=0 PeakCm={peak} Style={n} Shapes=737 MorphCm=0.04')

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
