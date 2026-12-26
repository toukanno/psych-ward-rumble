"""Isolated input routing and lifetime checks, without camera, model or video access."""
import importlib.util
from pathlib import Path
import sys,tempfile,unittest,struct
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

    def test_stop_during_detection_never_publishes(self):
        detector=app.mp.tasks.vision.FaceLandmarker.create_from_options.return_value.__enter__.return_value
        def stop_now(*_):
            self.file.with_suffix('.stop').touch()
            return Obj(face_blendshapes=[[Obj(category_name=k,score=.5) for k in app.CHANNELS]])
        detector.detect_for_video.side_effect=stop_now
        with self.assertRaisesRegex(RuntimeError,'No face'):app.track(self.params,self.file)
        self.assertFalse(self.file.exists())
        self.assertFalse(self.file.with_suffix('.stop').exists())
        self.cap.release.assert_called_once()

    def test_invalid_shape_values(self):
        for scores in ({}, {k:float('nan') for k in app.CHANNELS}, {k:2. for k in app.CHANNELS}):
            self.assertIsNone(app.blend_values(Obj(face_blendshapes=[[Obj(category_name=k,score=v) for k,v in scores.items()]])))
        self.assertEqual(len(app.blend_values(Obj(face_blendshapes=[[Obj(category_name=k,score=.5) for k in app.CHANNELS]]))),21)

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

if __name__=='__main__':unittest.main()
