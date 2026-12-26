"""Offline tests for the screenshot manifest; all images are synthetic test fixtures."""
import tempfile
import io
import contextlib
import json
import shutil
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

    def test_torso_evidence_required_on_every_frame(self):
        csvfile=self.saved/'VisualSeam.csv'
        legacy=csvfile.read_text().splitlines()
        self.assertEqual(VisualQA.seam_metrics(self.saved)['cases'],180)
        with self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
            VisualQA.seam_metrics(self.saved,torso_preview=True)
        for preview in (False,True):
            wanted='1' if preview else '0'
            rows=[legacy[0]+',ReducedTorso']+[row+','+wanted for row in legacy[1:]]
            csvfile.write_text('\n'.join(rows))
            self.assertEqual(VisualQA.seam_metrics(self.saved,torso_preview=preview)['cases'],180)
            for value in (None,'','1' if not preview else '0','1.0','2',' 1','0,1'):
                # 一部のフレームだけ証跡が壊れた場合も採用しない。
                rows[91]=legacy[91]+('' if value is None else ','+value)
                csvfile.write_text('\n'.join(rows))
                with self.subTest(mode=preview,value=value),self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
                    VisualQA.seam_metrics(self.saved,torso_preview=preview)
            rows[0]+=',ReducedTorso'
            csvfile.write_text('\n'.join(rows))
            with self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
                VisualQA.seam_metrics(self.saved,torso_preview=preview)

    def test_torso_cli_compares_full_baseline_with_preview(self):
        exe=self.saved/'Ward.exe'
        exe.touch()
        out=self.saved/'reduced'
        def generate(command,**kwargs):
            self.assertIn('-WardVisualQA',command)
            self.assertIn('-WardTorsoPreview',command)
            self.assertNotIn('-WardFullTorso',command)
            folder=out/'Saved'
            shutil.copytree(self.shots,folder/'Screenshots/Windows')
            shutil.copyfile(self.saved/'VisualQAComplete.txt',folder/'VisualQAComplete.txt')
            rows=(self.saved/'VisualSeam.csv').read_text().splitlines()
            (folder/'VisualSeam.csv').write_text('\n'.join([rows[0]+',ReducedTorso']+[row+',1' for row in rows[1:]]))
        args=['VisualQA.py',str(exe),str(out),'--torso-preview','--baseline',str(self.saved)]
        with patch.object(sys,'argv',args),patch.object(VisualQA.subprocess,'run',side_effect=generate) as launch, \
             contextlib.redirect_stdout(io.StringIO()):
            VisualQA.main()
        launch.assert_called_once()
        manifest=json.loads((out/'manifest.json').read_text(encoding='utf8'))
        self.assertTrue(manifest['torsoPreview'])
        self.assertEqual(manifest['seam']['cases'],180)
        report=json.loads((out/'comparison.json').read_text(encoding='utf8'))
        self.assertEqual(report['mode'],'full-vs-reduced-torso')
        self.assertEqual(report['count'],180)
        self.assertTrue(report['visualReviewRequired'])
        with self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
            VisualQA.compare(out/'Saved',out/'Saved',torso_preview=True)

    def test_torso_cli_rejects_unrelated_suites(self):
        for suite in ('--environment','--pose','--door','--facility','--hand'):
            args=['VisualQA.py','Ward.exe','output',suite,'--torso-preview']
            with self.subTest(suite=suite),patch.object(sys,'argv',args), \
                 patch.object(VisualQA.subprocess,'run') as launch,contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit) as exc:
                    VisualQA.main()
                self.assertEqual(exc.exception.code,2)
                launch.assert_not_called()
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

    def fixture_stage(self,stage):
        # 実機画像の代用ではなく、構図の取り違えを検査するための合成データ。
        def save(group,names,validator,**flags):
            folder=stage/group/'Saved'
            shots=folder/'Screenshots/Windows'
            shots.mkdir(parents=True)
            for i,name in enumerate(names):
                color=(255,i,80 if group=='DetailAfter' else 100)
                image=Image.new('RGB',VisualQA.SIZE,'black')
                ImageDraw.Draw(image).rectangle((4,4,43,27),fill=color)
                image.save(shots/name)
            suite='VisualQA' if group.startswith('Detail') or group in ('ThrowQA','TorsoQA') else group
            (folder/f'{suite}Complete.txt').write_text(str(len(names)))
            if suite=='VisualQA':
                rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid,MaxUVPixels']
                keys=VisualQA.expected(group.startswith('Detail'),throws=group=='ThrowQA')
                rows.extend(f'{p},{j},{v},0,1,52,1,0' for p,j,v,_ in keys)
                if group in ('VisualQA','TorsoQA'):
                    rows=[rows[0]+',ReducedTorso']+[r+(',1' if group=='TorsoQA' else ',0') for r in rows[1:]]
                (folder/'VisualSeam.csv').write_text('\n'.join(rows))
            if group=='EnvironmentQA':
                (folder/'EnvironmentMaterials.csv').write_text('Requests,Distinct\n120,4\n')
            data=validator(folder)
            data.update(flags)
            (folder.parent/'manifest.json').write_text(json.dumps(data),encoding='utf8')

        save('VisualQA',[name for *_,name in VisualQA.expected()],VisualQA.validate)
        save('TorsoQA',[name for *_,name in VisualQA.expected()],lambda folder:VisualQA.validate(folder,torso_preview=True))
        torso=VisualQA.compare(stage/'VisualQA/Saved',stage/'TorsoQA/Saved',torso_preview=True)
        (stage/'TorsoComparison.json').write_text(json.dumps(torso),encoding='utf8')
        save('EnvironmentQA',[f'Env_M{i}_V{j}.png' for i in range(7) for j in range(3)],VisualQA.validate_environment)
        save('PoseQA',[f'Pose_P{p}_A{a}_T{t}.png' for p in range(6) for a in range(5) for t in range(3)],VisualQA.validate_pose)
        save('FacilityQA',[f'Facility_M{i}_V{j}.png' for i in range(8) for j in range(2)],VisualQA.validate_facility)
        save('HandQA',[f'Hand_P{p}_M{m}_V{v}.png' for p in range(6) for m in range(3) for v in range(2)],VisualQA.validate_hand)
        save('DoorQA',[f'Door_P{p}_J{j}_T{t}.png' for p in range(6) for j in range(3) for t in range(3)],VisualQA.validate_door)
        save('ThrowQA',[name for *_,name in VisualQA.expected(throws=True)],
             lambda folder:VisualQA.validate(folder,throws=True),throwShots=True,detailShots=False)
        for preview,group in enumerate(('DetailBefore','DetailAfter')):
            save(group,[name for *_,name in VisualQA.expected(True)],lambda folder:VisualQA.validate(folder,True),
                 detailShots=True,faceDetails=bool(preview),secondaryMotion=bool(preview),socks=bool(preview))
        result=VisualQA.compare(stage/'DetailBefore/Saved',stage/'DetailAfter/Saved',True)
        result['mode']='preview-flags-same-build'
        (stage/'DetailComparison.json').write_text(json.dumps(result),encoding='utf8')

    def test_all_groups_have_matched_views(self):
        old,new=self.saved/'old',self.saved/'new'
        self.fixture_stage(new)
        shutil.copytree(new,old)
        report=VisualQA.compare_stages(old,new)
        self.assertEqual(report['count'],865)
        self.assertTrue(report['visualReviewRequired'])
        self.assertFalse(report['missingFromBaseline'])
        self.assertEqual(report['groups']['DoorQA']['count'],54)
        self.assertEqual(report['groups']['ThrowQA']['count'],72)
        self.assertEqual(report['groups']['TorsoQA']['count'],180)
        for key in ('DetailAfter','DetailBefore'):
            self.assertEqual(report['groups'][key]['count'],108)
            self.assertTrue(all(x['identical'] for x in report['groups'][key]['comparison']))
        shutil.rmtree(old/'TorsoQA')
        (old/'TorsoComparison.json').unlink()
        # 胴体比較導入前の通常撮影は ReducedTorso 列自体が存在しない。
        evidence=old/'VisualQA/Saved/VisualSeam.csv'
        evidence.write_text('\n'.join(line.rsplit(',',1)[0] for line in evidence.read_text().splitlines()))
        prior=VisualQA.compare_stages(old,new)
        self.assertEqual((prior['count'],prior['captureCount']),(685,865))
        self.assertEqual(prior['missingFromBaseline'],['TorsoQA'])
        shutil.rmtree(old/'ThrowQA')
        prior=VisualQA.compare_stages(old,new)
        self.assertEqual((prior['count'],prior['captureCount']),(613,865))
        self.assertEqual(prior['missingFromBaseline'],['ThrowQA','TorsoQA'])
        for group in ('DetailAfter','DetailBefore','DoorQA'):
            shutil.rmtree(old/group)
        (old/'DetailComparison.json').unlink()
        legacy=VisualQA.compare_stages(old,new)
        self.assertEqual(legacy['count'],343)
        self.assertEqual(legacy['captureCount'],865)
        self.assertEqual(legacy['missingFromBaseline'],['DetailAfter','DetailBefore','DoorQA','ThrowQA','TorsoQA'])
        with self.assertRaisesRegex(RuntimeError,'must differ'):
            VisualQA.compare_stages(new,new)

    def test_torso_preview_never_replaces_release_groups(self):
        stage=self.saved/'stage'
        self.fixture_stage(stage)
        for group in ('VisualQA','DetailBefore','DetailAfter','ThrowQA'):
            folder=stage/group
            manifest=folder/'manifest.json'
            source=manifest.read_text(encoding='utf8')
            data=json.loads(source)
            data['torsoPreview']=True
            manifest.write_text(json.dumps(data),encoding='utf8')
            with self.subTest(group=group),self.assertRaisesRegex(RuntimeError,'preview flags'):
                VisualQA.stage_captures(stage,baseline=True)
            manifest.write_text(source,encoding='utf8')
            # マニフェストが通常版を名乗っても、実メッシュを記録したCSVで判別する。
            evidence=folder/'Saved/VisualSeam.csv'
            original=evidence.read_text()
            lines=original.splitlines()
            if lines[0].endswith(',ReducedTorso'):
                lines=[line.rsplit(',',1)[0] for line in lines]
            evidence.write_text('\n'.join([lines[0]+',ReducedTorso']+[row+',1' for row in lines[1:]]))
            self.assertEqual(VisualQA.validate(folder/'Saved',group.startswith('Detail'),
                throws=group=='ThrowQA',torso_preview=True)['count'],data['count'])
            with self.subTest(group=group),self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
                VisualQA.stage_captures(stage)
            evidence.write_text(original)

    def test_torso_group_is_all_or_nothing(self):
        stage=self.saved/'stage'
        self.fixture_stage(stage)
        groups=VisualQA.stage_captures(stage)
        manifest=stage/'TorsoQA/manifest.json'
        info=json.loads(manifest.read_text(encoding='utf8'))
        info['torsoPreview']=False
        manifest.write_text(json.dumps(info),encoding='utf8')
        with self.assertRaisesRegex(RuntimeError,'preview flags'):
            VisualQA.stage_captures(stage,baseline=True)
        info['torsoPreview']=True
        manifest.write_text(json.dumps(info),encoding='utf8')
        for group in ('VisualQA','TorsoQA'):
            path=stage/group/'Saved/VisualSeam.csv'
            source=path.read_text()
            lines=source.splitlines()
            lines[-1]=lines[-1][:-1]+('1' if group=='VisualQA' else '0')
            path.write_text('\n'.join(lines))
            with self.subTest(group=group),self.assertRaisesRegex(RuntimeError,'ReducedTorso'):
                VisualQA.verify_torso_report(stage,groups)
            path.write_text(source)
        report=stage/'TorsoComparison.json'
        original=report.read_text(encoding='utf8')
        for field,bad in [('mode','preview-flags-same-build'),('count',179),('comparison',[])]:
            data=json.loads(original)
            data[field]=bad
            report.write_text(json.dumps(data),encoding='utf8')
            with self.assertRaisesRegex(RuntimeError,'Incomplete torso'):
                VisualQA.verify_torso_report(stage,groups)
        data=json.loads(original)
        data['comparison'][0]['afterSha256']='wrong'
        report.write_text(json.dumps(data),encoding='utf8')
        with self.assertRaisesRegex(RuntimeError,'Torso comparison mismatch'):
            VisualQA.stage_captures(stage,baseline=True)
        report.unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.stage_captures(stage,baseline=True)
        report.write_text(original,encoding='utf8')
        shutil.rmtree(stage/'TorsoQA')
        with self.assertRaisesRegex(RuntimeError,'180 captures'):
            VisualQA.stage_captures(stage,baseline=True)
        report.unlink()
        with self.assertRaisesRegex(RuntimeError,'180 captures'):
            VisualQA.stage_captures(stage)

    def test_mismatched_stage_evidence(self):
        stage=self.saved/'stage'
        self.fixture_stage(stage)
        groups=VisualQA.stage_captures(stage)
        report=stage/'DetailComparison.json'
        data=json.loads(report.read_text())
        data['comparison'][0]['beforeSha256']='bad'
        report.write_text(json.dumps(data))
        with self.assertRaisesRegex(RuntimeError,'comparison mismatch'):
            VisualQA.verify_detail_report(stage,groups)
        folder=stage/'DetailAfter'
        with self.assertRaisesRegex(RuntimeError,'preview flags'):
            VisualQA.verify_manifest(folder,groups['DetailAfter'],{'faceDetails':False})
        folder=stage/'VisualQA'
        path=folder/'Saved'/groups['VisualQA']['screenshots'][0]['file']
        Image.effect_noise(VisualQA.SIZE,40).save(path)
        with self.assertRaisesRegex(RuntimeError,'manifest mismatch'):
            VisualQA.stage_captures(stage,baseline=True)
        with self.assertRaisesRegex(RuntimeError,'changed after validation'):
            VisualQA.compare_views(folder/'Saved',folder/'Saved',groups['VisualQA'],groups['VisualQA'])

    def test_png_encoding_is_not_a_render_change(self):
        other=self.saved/'other'
        other.mkdir()
        original=self.shots/VisualQA.expected()[0][-1]
        entry=VisualQA.screenshot(self.saved,original.name)
        copy=other/entry['file']
        copy.parent.mkdir(parents=True)
        with Image.open(original) as img:
            img.save(copy,compress_level=0)
            a={'screenshots':[entry]}
            def compare():
                second=VisualQA.screenshot(other,original.name)
                self.assertNotEqual(entry['sha256'],second['sha256'])
                return VisualQA.compare_views(self.saved,other,a,{'screenshots':[second]})['comparison'][0]
            self.assertTrue(compare()['identical'])
            img.putpixel((0,0),(1,0,0))
            img.save(copy)
            self.assertFalse(compare()['identical'])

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

    def test_throw_capture_and_rejection_of_mixed_modes(self):
        keys=VisualQA.expected(throws=True)
        self.assertEqual(len(set(keys)),72)
        self.assertEqual(keys[0],(0,0,16,'Neck_P00_J0_V16.png'))
        self.assertEqual(keys[-1],(5,2,19,'Neck_P05_J2_V19.png'))
        exe=self.saved/'Ward.exe'
        exe.touch()
        out=self.saved/'throw'
        def generate(command,**kwargs):
            self.assertIn('-WardVisualQA',command)
            self.assertIn('-WardThrowShots',command)
            self.assertNotIn('-WardDetailShots',command)
            saved=out/'Saved'
            shots=saved/'Screenshots/Windows'
            shots.mkdir(parents=True)
            (saved/'VisualQAComplete.txt').write_text('72')
            rows=['Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid,MaxUVPixels']
            for i,(p,j,v,name) in enumerate(keys):
                rows.append(f'{p},{j},{v},0,1,52,1,0')
                shutil.copyfile(self.shots/VisualQA.expected()[i][-1],shots/name)
            (saved/'VisualSeam.csv').write_text('\n'.join(rows))
        with patch.object(VisualQA.subprocess,'run',side_effect=generate) as run:
            with self.assertRaises(ValueError):VisualQA.capture(exe,out,details=True,throws=True)
            run.assert_not_called()
            result=VisualQA.capture(exe,out,throws=True)
        self.assertEqual(result['seam']['cases'],72)
        self.assertEqual([item['view'] for item in result['screenshots'][:4]],
                         ['throw-windup','throw-release','throw-follow','throw-rear'])
        self.assertTrue(result['throwShots'])
        self.assertFalse(result['detailShots'])
        saved=out/'Saved'
        with self.assertRaises(RuntimeError):VisualQA.validate(saved,True)
        seam=saved/'VisualSeam.csv'
        seam.write_text(seam.read_text().replace('0,0,16,','0,0,10,',1))
        with self.assertRaisesRegex(RuntimeError,'Unexpected seam'):VisualQA.validate(saved,throws=True)

    def test_partial_throw_baseline_is_not_legacy(self):
        stage=self.saved/'stage'
        self.fixture_stage(stage)
        folder=stage/'ThrowQA'
        manifest=folder/'manifest.json'
        data=json.loads(manifest.read_text())
        data['throwShots']=False
        manifest.write_text(json.dumps(data))
        with self.assertRaisesRegex(RuntimeError,'preview flags'):
            VisualQA.stage_captures(stage,baseline=True)
        (folder/'Saved'/data['screenshots'][-1]['file']).unlink()
        with self.assertRaises(FileNotFoundError):
            VisualQA.stage_captures(stage,baseline=True)
        shutil.rmtree(folder)
        with self.assertRaisesRegex(RuntimeError,'72 captures'):
            VisualQA.stage_captures(stage)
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
        (self.saved/'EnvironmentQAError.txt').write_text('camera failed')
        with self.assertRaisesRegex(RuntimeError,'camera failed'):
            VisualQA.validate_environment(self.saved)
        (self.saved/'EnvironmentQAError.txt').unlink()
        shutil.copyfile(self.shots/'Env_M6_V1.png',self.shots/'Env_M6_V2.png')
        with self.assertRaisesRegex(RuntimeError,'Duplicate environment'):
            VisualQA.validate_environment(self.saved)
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
        for i in (1,2):
            shutil.copyfile(self.shots/'Pose_P5_A4_T0.png',self.shots/f'Pose_P5_A4_T{i}.png')
        with self.assertRaisesRegex(RuntimeError,'Frozen pose'):
            VisualQA.validate_pose(self.saved)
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
        for flag in ("--facility","--hand","--skin-preview","--throw-shots"):self.assertIn(flag,result.stdout)
        for flag in ("--facility","--hand","--skin-preview","--throw-shots"):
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
