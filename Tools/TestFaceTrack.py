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
        self.detector=detector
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

    def test_limits(self):
        self.assertEqual(app.sample({'jawOpen':1.3})[0],1.)
        self.assertEqual(app.sample({'jawOpen':-.2})[0],0.)
        with self.assertRaises(ValueError):app.sample({'jawOpen':float('nan')})

    def test_frozen_then_resume(self):
        self.params.camera=True
        self.cap.read.side_effect=[(True,i) for i in range(63)]+[(False,None)]
        state=[]
        def frozen(img,stamp):
            state.append(self.file.exists())
            return Obj(face_blendshapes=[[Obj(category_name='jawOpen',score=.2 if len(state)<=60 else .65)]])
        self.detector.detect_for_video.side_effect=frozen
        app.track(self.params,self.file)
        self.assertEqual(state[59:62],[True,False,True])

    def test_loss(self):
        self.params.camera=True
        self.cap.read.side_effect=[(True,i) for i in range(4)]+[(False,None)]
        data=[]
        def lost(img,stamp):
            data.append(struct.unpack('<21f',self.file.read_bytes())[0] if self.file.exists() else None)
            if len(data)==2:return Obj(face_blendshapes=[])
            return Obj(face_blendshapes=[[Obj(category_name='jawOpen',score=0 if len(data)==1 else 1)]])
        self.detector.detect_for_video.side_effect=lost
        app.track(self.params,self.file)
        self.assertEqual(data,[None,0,None,1])

    def test_loop(self):
        self.params.once=False
        self.cap.read.side_effect=[(True,1),(False,None),(True,2),(False,None),(False,None)]
        stamps=[]
        def loop(img,stamp):
            stamps.append(stamp)
            return Obj(face_blendshapes=[[Obj(category_name='jawOpen',score=.4)]])
        self.detector.detect_for_video.side_effect=loop
        app.track(self.params,self.file)
        self.assertEqual(len(stamps),2)
        self.assertGreater(stamps[1],stamps[0])
        self.cap.set.assert_called_with(app.cv2.CAP_PROP_POS_FRAMES,0)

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

    def test_two_faces_suspend_and_recover(self):
        self.cap.read.side_effect=[(True,i) for i in range(4)]+[(False,None)]
        data=[]
        def two(img,stamp):
            data.append(struct.unpack('<21f',self.file.read_bytes())[0] if self.file.exists() else None)
            return Obj(face_blendshapes=[[Obj(category_name="jawOpen",score=1. if len(data)>2 else 0.)]]*(2 if len(data)==2 else 1))
        self.detector.detect_for_video.side_effect=two
        app.track(self.params,self.file)
        self.assertEqual(data,[None,0,None,1])

    def test_stop_while_reading(self):
        def stopped():
            self.file.with_suffix('.stop').touch()
            return True,1
        self.cap.read.side_effect=stopped
        with self.assertRaisesRegex(RuntimeError,'No face'):app.track(self.params,self.file)
        self.assertFalse(self.file.exists())
        self.cap.release.assert_called_once()

    def test_independent_expressions(self):
        for i,key in enumerate(app.CHANNELS):
            values=app.sample({key:1})
            self.assertEqual([n for n,v in enumerate(values) if v],
                             [n for n,name in enumerate(app.CHANNELS) if name==key])

if __name__=='__main__':unittest.main()
