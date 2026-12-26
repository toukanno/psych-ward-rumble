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
        (self.saved/'VisualQAComplete.txt').write_text('180\n')
        rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid,MaxUVPixels']
        rows += [f'{p},{j},{v},0.0001,0.9999,52,1,0.00001' for p,j,v,_ in VisualQA.expected()]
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
    def test_mismatched_pair_refused(self):
        a={'screenshots':[{'file':'first.png'}]}
        b={'screenshots':[{'file':'other.png'}]}
        with self.assertRaisesRegex(RuntimeError,'different views'):
            VisualQA.compare_views(self.saved,self.saved,a,b)
        with self.assertRaises(ValueError):
            VisualQA.compare_views(self.saved,self.saved,a,{'screenshots':[]})

    def test_all_groups_have_matched_views(self):
        groups={'VisualQA':180,'EnvironmentQA':21,'PoseQA':90,'FacilityQA':16,'HandQA':36}
        for fn in ('validate','validate_environment','validate_pose','validate_facility','validate_hand'):
            patch.object(VisualQA,fn,return_value={}).start()
        def matched(left,right,*args):
            self.assertEqual(left.parent.name,right.parent.name)
            self.assertEqual(left.parent.parent.name,'old')
            self.assertEqual(right.parent.parent.name,'new')
            return {'count':groups[left.parent.name]}
        with patch.object(VisualQA,'compare_views',side_effect=matched):
            report=VisualQA.compare_stages(self.saved/'old',self.saved/'new')
        self.assertEqual(report['count'],343)
        self.assertTrue(report['visualReviewRequired'])
        self.assertEqual(set(report['groups']),set(groups))

    def test_geometry_gap_fails_despite_valid_screenshots(self):
        path=self.saved/'VisualSeam.csv'
        path.write_text(path.read_text().replace('0.0001,0.9999','0.29,0.9999',1))
        with self.assertRaisesRegex(RuntimeError,'geometry mismatch'):
            VisualQA.validate(self.saved)
    def test_uv_gap_and_duplicate_endpoints(self):
        path=self.saved/'VisualSeam.csv'
        source=path.read_text()
        for wrong in (',52,1,0.5',',50,1,0.0',',52,1,nan'):
            path.write_text(source.replace(',52,1,0.00001',wrong,1))
            with self.assertRaisesRegex(RuntimeError,'geometry mismatch'):
                VisualQA.seam_metrics(self.saved)
    def test_detail_capture_map_and_features(self):
        keys=VisualQA.expected(True)
        self.assertEqual(len(set(keys)),108)
        self.assertEqual({v for _,_,v,_ in keys},set(range(10,16)))
        (self.saved/'VisualQAComplete.txt').write_text('108')
        rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid,MaxUVPixels']
        for p,j,v,name in keys:
            rows.append(f'{p},{j},{v},0,1,52,1,0')
            # 同一の服装違いを模擬。実画像の検証結果には使わない。
            (self.shots/name).write_bytes((self.shots/VisualQA.expected()[v][-1]).read_bytes())
        (self.saved/'VisualSeam.csv').write_text('\n'.join(rows))
        result=VisualQA.validate(self.saved,True)
        self.assertEqual(result["count"],108)
        self.assertEqual(result["seam"]["maxUVPixels"],0)
        with self.assertRaises(RuntimeError):VisualQA.validate(self.saved)
        exe=self.saved/"Ward.exe"
        exe.touch()
        with patch.object(VisualQA.subprocess,"run") as run,patch.object(VisualQA,"validate",return_value={}):
            VisualQA.capture(exe,self.saved/"local",details=True,face_details=True,secondary=True,socks=True)
            command=run.call_args.args[0]
            for key in ("-WardVisualQA","-WardDetailShots","-WardFaceDetails","-WardSecondaryMotion","-WardSockPreview"):
                self.assertIn(key,command)
            self.assertNotIn("-WardSkinSSSPreview",command)
    def test_missing_metrics(self):
        (self.saved/'VisualSeam.csv').unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate(self.saved)
    def test_environment_review_is_pending(self):
        (self.saved/'EnvironmentMaterials.csv').write_text('Requests,Distinct\n120,4\n')
        (self.saved/'EnvironmentQAComplete.txt').write_text('21\n')
        for i in range(7):
            for j in range(3):
                image=Image.new('RGB',(48,32),'black')
                ImageDraw.Draw(image).rectangle((4,4,43,27),fill=(255,i*3+j,120))
                image.save(self.shots/f'Env_M{i}_V{j}.png')
        result=VisualQA.validate_environment(self.saved)
        self.assertEqual(result['count'],21)
        self.assertEqual(result['materialCache']['reuses'],116)
        self.assertGreater(result['screenshots'][0]['exposure']['nearBlackPct'],0)
        self.assertTrue(all(x['review']=='PENDING' for x in result['screenshots']))
        (self.shots/'Env_M6_V2.png').unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.validate_environment(self.saved)
    def test_exposure_and_material_limits(self):
        img=Image.new('L',(5,1))
        img.putdata([4,5,102,250,251])
        self.assertEqual(VisualQA.exposure(img),{'nearWhitePct':20.,'nearBlackPct':20.,'p01':4,'p50':102,'p99':251})
        for row in ('1,2','2,0','0,0','2,2\n3,1'):
            (self.saved/'EnvironmentMaterials.csv').write_text('Requests,Distinct\n'+row)
            with self.assertRaises(RuntimeError):VisualQA.material_stats(self.saved)

    def test_flags_are_isolated(self):
        exe=self.saved/'Ward.exe'
        exe.touch()
        with patch.object(VisualQA.subprocess,'run') as run,patch.object(VisualQA,'validate',return_value={}):
            with self.assertRaises(ValueError):
                VisualQA.capture(exe,self.saved/'invalid',side_part=True,secondary=True)
            VisualQA.capture(exe,self.saved/'side',side_part=True,ground=True)
            self.assertIn('-WardSidePart',run.call_args.args[0])
            self.assertIn('-WardGroundPreview',run.call_args.args[0])
        with patch.object(VisualQA.subprocess,'run') as run,patch.object(VisualQA,'validate_environment',return_value={}):
            VisualQA.capture_environment(exe,self.saved/'light',light_preview=True)
            self.assertIn('-WardLightPreview',run.call_args.args[0])
            self.assertNotIn('-WardSidePart',run.call_args.args[0])

    def test_door_frames_and_failures(self):
        (self.saved/'DoorQAComplete.txt').write_text('54')
        for p in range(6):
            for j in range(3):
                for phase in range(3):
                    frame=self.shots/f'Door_P{p}_J{j}_T{phase}.png'
                    frame.write_bytes((self.shots/VisualQA.expected()[phase][-1]).read_bytes())
        report=VisualQA.validate_door(self.saved)
        self.assertTrue(report['previewOnly'])
        self.assertTrue(report['visualReviewRequired'])
        self.assertEqual(report['count'],54)
        exe=self.saved/'Ward.exe'
        exe.touch()
        with patch.object(VisualQA.subprocess,'run') as run,patch.object(VisualQA,'validate_door',return_value={}):
            VisualQA.capture_door(exe,self.saved/'door')
            for opt in ('-WardDoorShots','-WardPoseQA'):
                self.assertIn(opt,run.call_args.args[0])
        (self.shots/'Door_P1_J1_T2.png').write_bytes((self.shots/'Door_P1_J1_T1.png').read_bytes())
        with self.assertRaisesRegex(RuntimeError,'Duplicate'):
            VisualQA.validate_door(self.saved)
        (self.saved/'DoorQAError.txt').write_text('Missing mesh')
        with self.assertRaisesRegex(RuntimeError,'Missing mesh'):
            VisualQA.validate_door(self.saved)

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
        for flag in ("--facility","--hand","--skin-preview"):self.assertIn(flag,result.stdout)
        for flag in ("--facility","--hand","--skin-preview"):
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
