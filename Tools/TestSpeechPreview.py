import struct
import tempfile
import unittest
import wave
from pathlib import Path
from unittest.mock import Mock

import SpeechPreview


class Preview(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.file = Path(tmp.name)/"speech.wav"
        self.dst = Path(tmp.name)/"current.ward"

    def encode(self, pcm, ch=1, width=2, rate=8000):
        with wave.open(str(self.file), "wb") as stream:
            stream.setparams((ch, width, rate, 0, "NONE", ""))
            stream.writeframes(struct.pack(f"<{len(pcm)}h", *pcm))

    def test_signed_stereo_and_release(self):
        # 合成した検査信号。実音声やカメラは使わない。
        self.encode([4200]*320 + [6400,-6400,-6400,6400]*160 + [0]*3200, 2)
        curve, step, duration = SpeechPreview.envelope(self.file)
        self.assertEqual((len(curve), step, duration), (13,.02,.26))
        self.assertEqual(curve[0], 0)
        self.assertTrue(0 < curve[1] < curve[2] <= .56)
        self.assertGreater(curve[2], curve[3])
        self.assertEqual(curve[-1], 0)

    def test_flawed_or_missing_data(self):
        for args in [([],), ([0]*160, 1, 1), ([0]*480, 3), ([0]*160, 1, 2, 64000)]:
            self.encode(*args)
            with self.assertRaises(ValueError):
                SpeechPreview.envelope(self.file)
        self.encode([40]*160)
        self.file.write_bytes(self.file.read_bytes()[:-4])
        with self.assertRaises(ValueError):
            SpeechPreview.envelope(self.file)

    def simulate(self, action=None):
        self.current = 0.
        self.observed = []
        self.game = Mock()
        self.game.poll.return_value = None
        sound = Mock(SND_FILENAME=1, SND_ASYNC=2, SND_NODEFAULT=4)
        def wait(dt):
            self.current += dt
            self.observed.append(round(struct.unpack("<f",self.dst.read_bytes())[0], 3))
            if action:
                action()
        result = SpeechPreview.play(self.file, ([0., .13, .35, .2], .02, .079), self.dst,
                                    self.game, sound, lambda: self.current, wait)
        sound.PlaySound.assert_called_with(None, 0)
        self.assertFalse(self.dst.exists() or self.dst.with_suffix(".tmp").exists())
        return result

    def test_realtime_and_cleanup(self):
        self.assertTrue(self.simulate())
        self.assertEqual(self.observed, [0., .13, .35, .2])

    def test_skip_late_frame(self):
        self.assertTrue(self.simulate(lambda: setattr(self,"current",self.current+.022)))
        self.assertEqual(self.observed,[0.,.35])

    def test_stop_and_exit(self):
        self.assertFalse(self.simulate(lambda: setattr(self.game.poll,"return_value",0)))
        self.assertEqual(self.observed,[0.])
        self.assertFalse(self.simulate(lambda: self.dst.with_suffix(".stop").touch()))
        self.assertEqual(self.observed,[0.])


if __name__ == "__main__":
    unittest.main()
