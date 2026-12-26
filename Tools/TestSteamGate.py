"""Synthetic offline fixtures; never presented as real Windows or Steam evidence."""
import csv,json,tempfile,unittest
from pathlib import Path
from zipfile import ZipFile
from PIL import Image,ImageDraw
from unittest.mock import patch
import VisualQA
import Release
from Release import REQUIRED
from ReleaseEvidence import GAMEPLAY_SHOTS,validate_matrix
from TestRelease import FIXTURE_SIZE,gameplay_frame
from TestReleaseEvidence import matrix,series
from SteamGate import (BASE_EVIDENCE,MANUAL,checked_entries,digest,make_manual_template,
                       read_json,stage,validate_candidate,validate_manual)

class Gate(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup)
        self.root=Path(temp.name);self.report=self.root/"report.json";self.archive=self.root/"game.zip"
        evidence=self.root/"Evidence";evidence.mkdir()
        (evidence/"Cases.txt").write_text("".join(f"{key}=1\n" for key in sorted(REQUIRED)))
        (evidence/"Runtime.txt").write_text("5.9.1 D3D11")
        (evidence/"NeckRim.csv").write_text("Style,Motion,UniqueRim,PeakGapCm,Frame,NormalError\n"+
            "".join(f"{i},{m},50,0,3,0\n" for i in range(6) for m in ("turn","lookUp","nod","run","throw","cart","hurt")))
        (evidence/"ExpressionDelta.csv").write_text("Style,Expression,ChangedVertices,PeakDeltaCm\n"+
            "".join(f"{i},{m},123,.1\n" for i in range(6) for m in ("Smile","Jaw")))
        size=patch.object(VisualQA,"SIZE",(24,16))
        size.start()
        self.addCleanup(size.stop)
        self.visual_fixture(evidence)
        self.rigs=[]
        for i in range(6):
            text=f"Style={i} Individual=1 Mapped=100 Controls=21 Shapes=15 MorphCm=.1 PeakCm=.4"
            (evidence/f"RigTest{i}.txt").write_text(text);self.rigs.append(dict(p.split("=") for p in text.split()))
        for name,records in (("Series.csv",series()),("Matrix.csv",matrix())):
            records=list(records)
            with (evidence/name).open("w",newline="") as f:
                writer=csv.DictWriter(f,fieldnames=records[0]);writer.writeheader();writer.writerows(records)
        (evidence/"Groom1080.csv").write_text("Width,Height,Quality,Run,Hair,Frames,MedianFrameMs,MedianGPUMs,MeanFPS,Low1PctFPS\n"+"".join(
            f"1920,1080,engine-default,{run},{hair},240,10,,100,60\n" for hair in (0,1) for run in (1,2,3)))
        (evidence/"AssetInventory.csv").write_text("Path,Size,SHA256\n"+"".join(
            f"Content/Real/WardCast{i}_Head.uasset,1,{'a'*64}\n" for i in range(6)))
        trace="".join(f"{i},1,0,0,0,0"+",-2:150:1000:-1:0"*6+"\n" for i in range(29,300,30))
        (evidence/"ReplayTrace.txt").write_text(trace+"---\n"+trace)
        capture_size=patch.object(Release,"GAMEPLAY_SIZE",FIXTURE_SIZE)
        capture_size.start()
        self.addCleanup(capture_size.stop)
        (evidence/"Screenshots").mkdir()
        for index,shot in enumerate(GAMEPLAY_SHOTS):
            (evidence/f"Screenshots/{shot}.png").write_bytes(gameplay_frame(index))
        for name in BASE_EVIDENCE:
            if name.startswith("Logs/"):
                file=evidence/name;file.parent.mkdir(exist_ok=True);file.write_text("synthetic fixture only")
        self.payload={"Windows/Ward.exe":b"MZ fixture","Windows/Ward/Binaries/Win64/Ward-Win64-Shipping.exe":b"MZ fixture",
                      "Windows/Ward/Content/Paks/game.pak":b"fake cooked content","Windows/FaceTrack.py":b"camera utility",
                      "Windows/FaceCapture.cmd":b"camera utility","Windows/Ward/Saved/Log.log":b"fixture",
                      "Windows/steam_appid.txt":b"123"}
        self.writezip()
        self.data={"schema":2,"candidateType":"steam-automated","cloudRequired":True,"engineVersion":"5.9.1",
            "sourceCommit":"a"*40,"archive":"game.zip","sha256":digest(self.archive),"rigs":self.rigs,
            "seriesRuns":90,"matrixRuns":90,"matrixSummary":validate_matrix(evidence/"Matrix.csv"),
            "visualReviewRequired":True,
            "evidence":{f.relative_to(evidence).as_posix():digest(f) for f in evidence.rglob("*")
                        if f.is_file()}}
        self.save()
    def visual_fixture(self,evidence):
        from VisualQA import ENV_VARIANTS,ENV_VIEWS,POSE_ACTIONS,FACILITY_SCENES,HAND_POSES
        names=[n for p,j,v,n in VisualQA.expected()]
        environments=[f"Env_M{i}_V{j}.png" for i in range(len(ENV_VARIANTS)) for j in range(len(ENV_VIEWS))]
        poses=[f"Pose_P{p}_A{a}_T{t}.png" for p in range(6) for a in range(len(POSE_ACTIONS)) for t in range(3)]
        facilities=[f"Facility_M{i}_V{j}.png" for i in range(len(FACILITY_SCENES)) for j in range(2)]
        hands=[f"Hand_P{p}_M{m}_V{v}.png" for p in range(6) for m in range(len(HAND_POSES)) for v in range(2)]
        for suite,checks,validator in (("VisualQA",names,VisualQA.validate),
                ("EnvironmentQA",environments,VisualQA.validate_environment),("PoseQA",poses,VisualQA.validate_pose),
                ("FacilityQA",facilities,VisualQA.validate_facility),("HandQA",hands,VisualQA.validate_hand)):
            saved=evidence/suite/"Saved"
            shots=saved/"Screenshots/Windows"
            shots.mkdir(parents=True)
            (saved/f"{suite}Complete.txt").write_text(str(len(checks)))
            if suite=="VisualQA":
                (saved/"VisualSeam.csv").write_text("Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid\n"+
                    "".join(f"{p},{j},{v},0,1,50,1\n" for p,j,v,n in VisualQA.expected()))
            for i,name in enumerate(checks):
                img=Image.new("RGB",VisualQA.SIZE,"black")
                ImageDraw.Draw(img).rectangle((3,3,20,12),fill=(255,i,80))
                img.save(shots/name)
            (saved.parent/"manifest.json").write_text(json.dumps(validator(saved)))
    def writezip(self):
        with ZipFile(self.archive,"w") as z:
            for name,contents in self.payload.items():z.writestr(name,contents)
    def save(self):
        self.report.write_text(json.dumps(self.data))
    def test_preview(self):
        out=self.root/"depot";stage(self.report,out,"123","124")
        self.assertTrue((out/"content/Ward.exe").is_file())
        self.assertFalse((out/"content/FaceCapture.cmd").exists())
        self.assertFalse((out/"content/steam_appid.txt").exists())
        self.assertIn('"Preview" "1"',(out/"preview.vdf").read_text())
        self.assertNotIn("SetLive",(out/"preview.vdf").read_text())
        self.assertFalse((out/"private-upload.vdf").exists())
        with self.assertRaises(FileExistsError):stage(self.report,out,"123","124")
    def test_private_config_opt_in(self):
        out=self.root/"depot";stage(self.report,out,"123","124",True)
        self.assertIn('"Preview" "0"',(out/"private-upload.vdf").read_text())
        self.assertNotIn("SetLive",(out/"private-upload.vdf").read_text())
    def test_wrong_version_or_hash(self):
        self.data["engineVersion"]="5.8.1";self.save()
        with self.assertRaises(ValueError):validate_candidate(self.report)
        self.data["engineVersion"]="5.9.1";self.data["sha256"]="0"*64;self.save()
        with self.assertRaises(ValueError):validate_candidate(self.report)
    def test_tampered_evidence(self):
        (self.root/"Evidence/Cases.txt").write_text("Fake=1")
        with self.assertRaises(ValueError):validate_candidate(self.report)
    def test_all_gameplay_shots_required(self):
        required={key for key in BASE_EVIDENCE if key.startswith("Screenshots/")}
        self.assertEqual(len(required),26)
        for key in sorted(required):
            with self.subTest(key=key):
                original=self.data["evidence"].pop(key)
                self.save()
                with self.assertRaisesRegex(ValueError,"Required evidence missing"):
                    validate_candidate(self.report)
                self.data["evidence"][key]=original
    def test_duplicate_comic_shots_even_with_matching_hash(self):
        key="Screenshots/ComicRejected.png"
        target=self.root/"Evidence"/key
        target.write_bytes((target.parent/"ComicApproved.png").read_bytes())
        self.data["evidence"][key]=digest(target)
        self.save()
        with self.assertRaisesRegex(RuntimeError,"Duplicate.*ComicApproved and ComicRejected"):
            validate_candidate(self.report)
    def test_corrupt_settings_shot_even_with_matching_hash(self):
        key="Screenshots/Settings.png"
        file=self.root/"Evidence"/key
        file.write_bytes(b"invalid PNG")
        self.data["evidence"][key]=digest(file)
        self.save()
        with self.assertRaisesRegex(RuntimeError,"Bad screenshot Settings"):
            validate_candidate(self.report)
    def test_repeated_placeholder_is_not_a_replay(self):
        key="ReplayTrace.txt"
        file=self.root/"Evidence"/key
        file.write_text(("junk\n"*10)+"---\n"+("junk\n"*10))
        self.data["evidence"][key]=digest(file)
        self.save()
        with self.assertRaisesRegex(ValueError,"Invalid replay snapshot"):
            validate_candidate(self.report)
    def test_groom_benchmark_settings_and_runs(self):
        key="Groom1080.csv"
        file=self.root/"Evidence"/key
        baseline=file.read_text()
        for old,new in (("1920,1080","1280,720"),("engine-default","low"),
                        ("engine-default,2,0","engine-default,1,0")):
            with self.subTest(old=old):
                file.write_text(baseline.replace(old,new,1))
                self.data["evidence"][key]=digest(file)
                self.save()
                with self.assertRaisesRegex(ValueError,"Groom1080"):
                    validate_candidate(self.report)
    def test_invalid_zip_paths(self):
        for name in ("Windows/../outside","Windows/CON.txt","Windows/ward.exe","/Windows/unsafe"):
            self.payload[name]=b"bad";self.writezip()
            with ZipFile(self.archive) as z:
                with self.assertRaises(ValueError,msg=name):checked_entries(z)
            del self.payload[name]
    def test_no_cooked_content(self):
        del self.payload["Windows/Ward/Content/Paks/game.pak"];self.writezip()
        self.data["sha256"]=digest(self.archive);self.save()
        with self.assertRaises(ValueError):validate_candidate(self.report)
    def test_manual_block(self):
        path=self.root/"manual.json";make_manual_template(self.report,path)
        with self.assertRaises(ValueError):validate_manual(self.data,path)
        form=read_json(path);form["tester"]="Synthetic tester";form["machine"]="Fixture only"
        for key in MANUAL:form["checks"][key].update(status="pass",evidence="Fixture only")
        path.write_text(json.dumps(form));validate_manual(self.data,path)
        form["archiveSHA256"]="0"*64;path.write_text(json.dumps(form))
        with self.assertRaises(ValueError):validate_manual(self.data,path)
    def test_unlisted_visual_evidence(self):
        del self.data["evidence"]["PoseQA/Saved/Screenshots/Windows/Pose_P0_A0_T0.png"]
        self.save()
        with self.assertRaisesRegex(ValueError,"Missing screenshot evidence"):validate_candidate(self.report)
    def test_missing_facility_evidence(self):
        del self.data["evidence"]["FacilityQA/manifest.json"]
        self.save()
        with self.assertRaisesRegex(ValueError,"Required evidence missing"):validate_candidate(self.report)
    def test_missing_hand_evidence(self):
        del self.data["evidence"]["HandQA/manifest.json"]
        self.save()
        with self.assertRaisesRegex(ValueError,"Required evidence missing"):validate_candidate(self.report)
    def test_forged_visual_manifest(self):
        key="EnvironmentQA/manifest.json"
        file=self.root/"Evidence"/key
        manifest=read_json(file)
        manifest["count"]=0
        file.write_text(json.dumps(manifest))
        self.data["evidence"][key]=digest(file)
        self.save()
        with self.assertRaisesRegex(ValueError,"manifest mismatch"):validate_candidate(self.report)
    def test_missing_rig(self):
        del self.data["evidence"]["RigTest5.txt"];self.save()
        with self.assertRaises(ValueError):validate_candidate(self.report)
if __name__=="__main__":unittest.main()
