"""Offline tests for the screenshot manifest; all images are synthetic test fixtures."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from PIL import Image, ImageDraw
import VisualQA

class Captures(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.saved=Path(tmp.name)
        self.shots=self.saved/'Screenshots/Windows'
        self.shots.mkdir(parents=True)
        self.addCleanup(patch.stopall)
        patch.object(VisualQA,'SIZE',(48,32)).start()
        (self.saved/'VisualQAComplete.txt').write_text('180\n')
        rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid']
        rows += [f'{p},{j},{v},0.0001,0.9999,50,1' for p,j,v,_ in VisualQA.expected()]
        (self.saved/'VisualSeam.csv').write_text('\n'.join(rows)+'\n')
        for i,(_,_,_,name) in enumerate(VisualQA.expected()):
            image=Image.new('RGB',(48,32),'black')
            ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,i,120))
            image.save(self.shots/name)
    def test_complete_is_not_visual_approval(self):
        report=VisualQA.validate(self.saved)
        self.assertEqual(report['count'],180)
        self.assertTrue(report['visualReviewRequired'])
        self.assertTrue(all(x['review']=='PENDING' for x in report['screenshots']))
    def test_comparison_not_approval(self):
        report=VisualQA.compare(self.saved,self.saved)
        self.assertEqual(report['count'],180)
        self.assertTrue(all(x['identical'] and x['meanAbsoluteError']==0 and x['review']=='PENDING' for x in report['comparison']))
    def test_geometry_gap_fails_despite_valid_screenshots(self):
        path=self.saved/'VisualSeam.csv'
        path.write_text(path.read_text().replace('0.0001,0.9999','0.29,0.9999',1))
        with self.assertRaisesRegex(RuntimeError,'geometry mismatch'):
            VisualQA.validate(self.saved)
    def test_missing_metrics(self):
        (self.saved/'VisualSeam.csv').unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate(self.saved)
    def test_environment_review_is_pending(self):
        (self.saved/'EnvironmentQAComplete.txt').write_text('21\n')
        for i in range(7):
            for j in range(3):
                image=Image.new('RGB',(48,32),'black')
                ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,i*3+j,120))
                image.save(self.shots/f'Env_M{i}_V{j}.png')
        result=VisualQA.validate_environment(self.saved)
        self.assertEqual(result['count'],21)
        self.assertTrue(all(x['review']=='PENDING' for x in result['screenshots']))
        (self.shots/'Env_M6_V2.png').unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate_environment(self.saved)
    def test_pose_review_is_pending(self):
        (self.saved/'PoseQAComplete.txt').write_text('90\n')
        for p in range(6):
            for a in range(5):
                for t in range(3):
                    image=Image.new('RGB',(48,32),'black')
                    ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,p*15+a*3+t,120))
                    image.save(self.shots/f'Pose_P{p}_A{a}_T{t}.png')
        result=VisualQA.validate_pose(self.saved)
        self.assertEqual(result['count'],90)
        self.assertTrue(all(x['review']=='PENDING' for x in result['screenshots']))
        (self.shots/'Pose_P5_A4_T2.png').unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate_pose(self.saved)
    def test_facility_review_is_pending_and_isolated(self):
        (self.saved/'FacilityQAComplete.txt').write_text('16\n')
        for scene in range(8):
            for view in range(2):
                image=Image.new('RGB',(48,32),'black')
                ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,scene*2+view,120))
                image.save(self.shots/f'Facility_M{scene}_V{view}.png')
        result=VisualQA.validate_facility(self.saved)
        self.assertEqual(result['count'],16)
        self.assertTrue(result['previewOnly'])
        self.assertTrue(all(x['review']=='PENDING' for x in result['screenshots']))
        a=self.shots/'Facility_M7_V0.png'
        b=self.shots/'Facility_M7_V1.png'
        b.write_bytes(a.read_bytes())
        with self.assertRaisesRegex(RuntimeError,'Duplicate'):
            VisualQA.validate_facility(self.saved)
        b.unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate_facility(self.saved)
    def test_missing_capture(self):
        (self.shots/VisualQA.expected()[-1][3]).unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate(self.saved)
    def test_blank_capture(self):
        Image.new('RGB',(48,32),'black').save(self.shots/VisualQA.expected()[0][3])
        with self.assertRaisesRegex(RuntimeError,'Blank'):
            VisualQA.validate(self.saved)
    def test_duplicate_capture(self):
        a,b=VisualQA.expected()[:2]
        (self.shots/b[3]).write_bytes((self.shots/a[3]).read_bytes())
        with self.assertRaisesRegex(RuntimeError,'Duplicate'):
            VisualQA.validate(self.saved)
    def test_wrong_resolution(self):
        Image.new('RGB',(24,24)).save(self.shots/VisualQA.expected()[0][3])
        with self.assertRaisesRegex(RuntimeError,'Invalid'):
            VisualQA.validate(self.saved)
    def test_missing_completion(self):
        (self.saved/'VisualQAComplete.txt').unlink()
        with self.assertRaisesRegex(RuntimeError,'did not complete'):
            VisualQA.validate(self.saved)

if __name__=='__main__':
    unittest.main()
