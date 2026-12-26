"""Synthetic offline fixtures; never presented as real Windows or Steam evidence."""
import csv,json,tempfile,unittest
from pathlib import Path
from zipfile import ZipFile
from PIL import Image
from Release import REQUIRED
from ReleaseEvidence import validate_matrix
from TestReleaseEvidence import matrix,series
from SteamGate import (BASE_EVIDENCE,MANUAL,checked_entries,digest,make_manual_template,
                       read_json,stage,validate_candidate,validate_manual)

class Gate(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup)
        self.root=Path(temp.name);self.report=self.root/"report.json";self.archive=self.root/"game.zip"
        evidence=self.root/"Evidence";evidence.mkdir()
        (evidence/"Cases.txt").write_text("".join(f"{key}=1\n" for key in sorted(REQUIRED)))
        self.rigs=[]
        for i in range(6):
            text=f"Style={i} Individual=1 Mapped=100 Controls=21 Shapes=15 MorphCm=.1 PeakCm=.4"
            (evidence/f"RigTest{i}.txt").write_text(text);self.rigs.append(dict(p.split("=") for p in text.split()))
        for name,records in (("Series.csv",series()),("Matrix.csv",matrix())):
            records=list(records)
            with (evidence/name).open("w",newline="") as f:
                writer=csv.DictWriter(f,fieldnames=records[0]);writer.writeheader();writer.writerows(records)
        (evidence/"Groom1080.csv").write_text("Hair,Frames,MedianFrameMs,MeanFPS,Low1PctFPS\n"+"".join(
            f"{hair},240,10,100,60\n" for hair in (0,1) for _ in range(3)))
        (evidence/"AssetInventory.csv").write_text("Path,Size,SHA256\n"+"".join(
            f"Content/Real/WardCast{i}_Head.uasset,1,{'a'*64}\n" for i in range(6)))
        trace="".join(f"{i},fixture\n" for i in range(10))
        (evidence/"ReplayTrace.txt").write_text(trace+"---\n"+trace)
        for name in BASE_EVIDENCE:
            if name.endswith(".png"):
                file=evidence/name;file.parent.mkdir(exist_ok=True)
                Image.effect_noise((400,240),40).convert("RGB").save(file)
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
            "evidence":{name:digest(evidence/name) for name in BASE_EVIDENCE}}
        self.save()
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
    def test_missing_rig(self):
        del self.data["evidence"]["RigTest5.txt"];self.save()
        with self.assertRaises(ValueError):validate_candidate(self.report)
if __name__=="__main__":unittest.main()
