"""Offline release gates. No Unreal processes, sign-in or cloud traffic."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import Release


class Gates(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.assets = [self.root / f'actor{n}.uasset' for n in range(6)]
        for n, asset in enumerate(self.assets):
            asset.write_bytes(bytes([n]))
        self.win = self.root / 'Windows'
        self.win.mkdir()
        for file in ['Ward.exe', 'FaceTrack.py', 'FaceCapture.cmd']:
            (self.win / file).touch()
        self.saved = self.root / 'Test/Saved'
        shots = self.saved / 'Screenshots/Windows'
        shots.mkdir(parents=True)
        for n in (1, 3, 6, 15, 19, 42):
            (shots / f'Ward{n}.png').write_bytes(b'\x89PNG\r\n\x1a\n')
        (shots / 'Curtain.png').write_bytes(b'\x89PNG\r\n\x1a\n')
        for n in range(6):
            self.write(n, 1, .25)

    def write(self, n, individual, peak):
        (self.saved / f'RigTest{n}.txt').write_text(
            f'Individual={individual} Mapped=870 Controls=263 Capture=0 PeakCm={peak}')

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


if __name__ == '__main__':
    unittest.main()
