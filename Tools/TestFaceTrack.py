"""Isolated input routing and lifetime checks, without camera, model or video access."""
import importlib.util
from pathlib import Path
import sys,tempfile,unittest,struct,wave
from types import SimpleNamespace as Obj
from unittest.mock import patch,MagicMock
m=importlib.util.spec_from_file_location('test_capture',Path(__file__).with_name('FaceTrack.py'))
app=importlib.util.module_from_spec(m)
with patch.dict(sys.modules,cv2=MagicMock(),mediapipe=MagicMock()):m.loader.exec_module(app)

class Inputs(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.file=Path(self.tmp.name)/'current.ward'
        self.params=Obj(camera=False,device=0,video='fixture.mp4',once=True,model=None,game=None)
        self.cap=MagicMock()
        self.cap.isOpened.return_value=True
        self.cap.get.return_value=60
        self.cap.read.side_effect=[(True,1),(True,2),(False,None)]
        app.cv2.VideoCapture.reset_mock()
        app.cv2.VideoCapture.return_value=self.cap
        app.model=lambda _:b''
        self.record=[]
        detector=app.mp.tasks.vision.FaceLandmarker.create_from_options.return_value.__enter__.return_value
        def detect(img,stamp):
            if self.file.exists():self.record.append(struct.unpack('<21f',self.file.read_bytes()))
            return Obj(face_blendshapes=[[Obj(category_name=k,score=1. if k=='eyeBlinkLeft' else 0.) for k in app.CHANNELS]])
        detector.detect_for_video.side_effect=detect

    def test_clip_does_not_open_device(self):
        app.track(self.params,self.file)
        app.cv2.VideoCapture.assert_called_once_with('fixture.mp4')
        self.assertFalse(self.file.exists())
        self.cap.release.assert_called_once()

    def test_eye_order(self):
        app.track(self.params,self.file)
        self.assertEqual(self.record[0][1],1.)
        self.assertEqual(self.record[0][11],0.)
        self.assertEqual(sum(self.record[0]),1.)

    def test_stop(self):
        self.params.camera=True
        self.file.with_suffix('.stop').touch()
        with self.assertRaisesRegex(RuntimeError,'No face'):app.track(self.params,self.file)
        self.cap.read.assert_not_called()
        self.cap.release.assert_called_once()

    def test_busy(self):
        self.params.camera=True
        self.cap.isOpened.return_value=False
        with self.assertRaisesRegex(RuntimeError,'カメラ'):app.track(self.params,self.file)
        self.cap.release.assert_called_once()

    def test_unplug(self):
        self.params.camera=True
        app.track(self.params,self.file)
        self.cap.release.assert_called_once()
        self.assertFalse(self.file.exists())

    def wav(self, levels, width=2, channels=1):
        # 1区間100msの振幅試験用PCM。ステレオは左右逆位相で相殺を検出する。
        path = self.file.with_suffix('.wav')
        with wave.open(str(path),'wb') as out:
            out.setparams((channels,width,8000,0,'NONE','not compressed'))
            for level in levels:
                amplitude = int(level * (1 << (8 * width - 1)))
                pair = b''.join(((128 if width==1 else 0) + amplitude * sign * (-1)**channel)
                                .to_bytes(width,'little',signed=width!=1)
                                for sign in (1,-1) for channel in range(channels))
                out.writeframes(pair*400)
        self.params.dialogue_wav = path
        return path

    def test_dialogue_sampling(self):
        for width in range(1,5):
            for channels in (1,2):
                with self.subTest(width=width,channels=channels):
                    path = self.wav([0.,.02,.065,.5,0.],width,channels)
                    with wave.open(str(path),'rb') as source:
                        clip = app.Dialogue(source)
                        self.assertIsNone(clip.jaw(-.001))
                        self.assertIsNone(clip.jaw(.5))
                        self.assertEqual(clip.jaw(.05),0.)
                        self.assertAlmostEqual(clip.jaw(.35),.8)
                        self.assertEqual(clip.jaw(.45),0.)
                        # 時刻が前後しても結果が再現すること。
                        self.assertTrue(0. < clip.jaw(.15) < clip.jaw(.25) < clip.jaw(.35))
                        self.assertAlmostEqual(clip.jaw(.35),.8)

    def track_frames(self, frames):
        # 実際の時刻、カメラ、ゲーム起動に依存せず、書き出した21chを検証する。
        clock = [0.]
        source = iter(frames)
        def read():
            item = next(source,None)
            if item is None:
                return False,None
            clock[0],visible = item
            return True,visible
        self.cap.read.side_effect = read
        self.cap.get.return_value = 10
        detector = app.mp.tasks.vision.FaceLandmarker.create_from_options.return_value.__enter__.return_value
        # browInnerUpは左右で共通の検出値を使う。
        scores = [Obj(category_name=k,score=.25 if k=='jawOpen' else i/32.)
                  for i,k in enumerate(dict.fromkeys(app.CHANNELS))]
        detector.detect_for_video.side_effect = lambda visible,stamp: Obj(face_blendshapes=[scores] if visible else [])
        written = []
        replace = Path.replace
        def save(tmp,dst):
            written.append(struct.unpack('<21f',tmp.read_bytes()))
            return replace(tmp,dst)
        with patch.object(app.mp,'Image',side_effect=lambda **kw:kw['data']), \
             patch.object(app.cv2,'cvtColor',side_effect=lambda frame,_:frame), \
             patch.object(app.time,'monotonic',side_effect=lambda:clock[0]), \
             patch.object(app.time,'sleep'), patch.object(Path,'replace',save):
            app.track(self.params,self.file)
        self.assertFalse(self.file.exists())
        self.cap.release.assert_called_once()
        expected = {s.category_name:s.score for s in scores}
        for values in written:
            self.assertEqual(values[1:],tuple(expected[k] for k in app.CHANNELS[1:]))
        return [round(values[0],3) for values in written]

    def test_video_dialogue_loop_and_recovery(self):
        self.wav([.4])
        self.params.dialogue_delay = .1
        self.params.once = False
        # 遅い処理を模擬する。動画の時刻は実時間ではなくフレーム番号で決まる。
        frames = [(0.,True),(1.,True),(2.,True),None,(3.,True),(4.,True),(5.,True)]
        self.assertEqual(self.track_frames(frames),[.25,.8,.25]*2)
        self.assertTrue(self.cap.set.called)

    def test_camera_delay_and_temporary_loss(self):
        self.wav([.4])
        self.params.camera = True
        self.params.dialogue_delay = .1
        frames = [(0.,False),(1.,True),(1.08,False),(1.15,True),(1.22,True)]
        self.assertEqual(self.track_frames(frames),[.25,.8,.25])

    def test_exact_end_after_delay(self):
        self.wav([.4])
        self.params.dialogue_delay = .2
        frames = [(0.,True),(.1,True),(.2,True),(.3,True)]
        self.assertEqual(self.track_frames(frames),[.25,.25,.8,.25])

    def test_bad_dialogue_is_rejected_before_input(self):
        self.params.camera = True
        for path in (self.wav([.25],channels=3),self.file.with_suffix('.missing')):
            self.params.dialogue_wav = path
            with self.assertRaisesRegex(RuntimeError,'台詞'):app.track(self.params,self.file)
        path = self.wav([.25])
        data = path.read_bytes()
        for bad in (data[:-4],data[:10],b'not a wave file'):
            path.write_bytes(bad)
            with self.assertRaisesRegex(RuntimeError,'台詞'):app.track(self.params,self.file)
        for delay in (-1.,float('nan'),float('inf')):
            self.params.dialogue_delay = delay
            with self.assertRaisesRegex(RuntimeError,'delay'):app.track(self.params,self.file)
        self.params.dialogue_delay = 1.
        self.params.dialogue_wav = None
        with self.assertRaisesRegex(RuntimeError,'delay'):app.track(self.params,self.file)
        app.cv2.VideoCapture.assert_not_called()

if __name__=='__main__':unittest.main()
