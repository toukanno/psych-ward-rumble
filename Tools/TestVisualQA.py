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
