"""Offline tests for the screenshot manifest; all images are synthetic test fixtures."""
import tempfile
import unittest
import sys
import subprocess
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
        (self.saved/'VisualQAComplete.txt').write_text('216\n')
        rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid']
        rows += [f'{p},{j},{v},0.0001,0.9999,50,1' for p,j,v,_ in VisualQA.expected()]
        (self.saved/'VisualSeam.csv').write_text('\n'.join(rows)+'\n')
        for i,(_,_,_,name) in enumerate(VisualQA.expected()):
            image=Image.new('RGB',(48,32),'black')
            ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,i,120))
            image.save(self.shots/name)
    def test_complete_is_not_visual_approval(self):
        report=VisualQA.validate(self.saved)
        self.assertEqual(report['count'],216)
        self.assertTrue(report['visualReviewRequired'])
        self.assertTrue(all(x['review']=='PENDING' for x in report['screenshots']))
    def test_levels_report_clipping_for_review(self):
        image=Image.new("L",(4,1))
        image.putdata([4,5,250,251])
        data=VisualQA.exposure(image)
        self.assertEqual(data,dict(mean=127.5,nearBlack=.25,nearWhite=.25))
        self.assertIn("exposure",VisualQA.validate(self.saved)["screenshots"][0])

    def test_normal_capture_matches_fresh_validation(self):
        import shutil
        exe=self.saved/"example.exe"
        exe.touch()
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        target=Path(temp.name)/"Capture"
        with patch.object(VisualQA.subprocess,"run",side_effect=lambda *a,**k:shutil.copytree(self.saved,target/"Saved")):
            manifest=VisualQA.capture(exe,target)
        self.assertEqual(manifest,VisualQA.validate(target/"Saved"))
        with self.assertRaises(ValueError):VisualQA.capture(exe,target,True,True)

    def test_comparison_not_approval(self):
        report=VisualQA.compare(self.saved,self.saved)
        self.assertEqual(report['count'],216)
        self.assertTrue(all(x['identical'] and x['meanAbsoluteError']==0 and x['review']=='PENDING' for x in report['comparison']))
    def test_legacy_baseline_matches_each_costume_by_view(self):
        import shutil
        earlier = self.saved / "previous"
        earlier.mkdir()
        shutil.copytree(self.shots, earlier / "Screenshots/Windows")
        (earlier / "VisualQAComplete.txt").write_text("180")
        rows = (self.saved / "VisualSeam.csv").read_text().splitlines()
        old = [line for line in rows[1:] if int(line.split(",")[2]) < 10]
        (earlier / "VisualSeam.csv").write_text("\n".join([rows[0], *old]))
        for _, _, view, name in VisualQA.expected():
            if view >= 10:
                (earlier / "Screenshots/Windows" / name).unlink()
        with self.assertRaises(RuntimeError):
            VisualQA.validate(earlier)
        report = VisualQA.compare(earlier, self.saved)
        self.assertTrue(report["legacyFraming"])
        self.assertEqual(report["count"], 180)
        self.assertTrue(all(row["identical"] for row in report["comparison"]))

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
        (self.saved/'EnvironmentQAComplete.txt').write_text('28\n')
        for i in range(7):
            for j in range(4):
                image=Image.new('RGB',(48,32),'black')
                ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,i*4+j,120))
                image.save(self.shots/f'Env_M{i}_V{j}.png')
        result=VisualQA.validate_environment(self.saved)
        self.assertEqual(result['count'],28)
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
    def test_cli_registers_all_modes_before_parsing(self):
        result=subprocess.run([sys.executable,str(Path(VisualQA.__file__)),"--help"],capture_output=True,text=True,check=True)
        for flag in ("--facility","--hand","--skin-preview","--face-study","--side-part"):self.assertIn(flag,result.stdout)
        for flag in ("--facility","--hand","--skin-preview","--face-study","--side-part"):
            result=subprocess.run([sys.executable,str(Path(VisualQA.__file__)),str(self.saved/"absent.exe"),str(self.saved/"output"),flag],capture_output=True,text=True)
            self.assertIn("FileNotFoundError",result.stderr)
            self.assertNotIn("unrecognized arguments",result.stderr)
    def test_hand_preview_is_not_gameplay_approval(self):
        (self.saved/'HandQAComplete.txt').write_text('36\n')
        for p in range(6):
            for m in range(3):
                for v in range(2):
                    image=Image.new('RGB',(48,32),'black')
                    ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,p*6+m*2+v,120))
                    image.save(self.shots/f'Hand_P{p}_M{m}_V{v}.png')
        result=VisualQA.validate_hand(self.saved)
        self.assertEqual(result['count'],36)
        self.assertTrue(result['previewOnly'])
        self.assertTrue(all(x['review']=='PENDING' for x in result['screenshots']))
        (self.shots/'Hand_P5_M2_V1.png').unlink()
        with self.assertRaises(FileNotFoundError):VisualQA.validate_hand(self.saved)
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
