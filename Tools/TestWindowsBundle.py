"""Offline tests with temporary files. These are not real game binaries or captures."""
from pathlib import Path
import hashlib
import json
import tempfile
import unittest
from unittest.mock import Mock, patch
import zipfile
from PIL import Image

import WindowsBundle as bundle
from ReleaseEvidence import GAMEPLAY_SHOTS


class Delivery(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()/"病棟 UE"
        self.stage = self.root/"Saved/Release/tmp"
        self.win = self.stage/"Windows"
        self.builds = self.root/"Dist/TestBuilds"
        self.report = dict(run="1234", engine="5.9.0", sourceSHA256="0"*64, screenshots={"Test":len(GAMEPLAY_SHOTS)},
                           generatedSHA256="1"*64, seriesMatches=90, matrixMatches=90, benchmark={"runs":12})
        audit=bundle.AssetAudit
        for key,value in (("DIMENSIONS",{}),("PROFILE_DIMENSIONS",{n:(16,16) for n in audit.PROFILE_DIMENSIONS})):
            override=patch.object(audit,key,value)
            override.start()
            self.addCleanup(override.stop)
        (self.root/"Art").mkdir(parents=True)
        (self.root/"Content/Real").mkdir(parents=True)
        for name in audit.PROFILE_DIMENSIONS:
            Image.new("RGB",(16,16)).save(self.root/f"Art/{name}.png")
        self.packages=list(audit.PROFILE_DIMENSIONS)+audit.FACE_MATERIALS+audit.FALLBACK_MATERIALS
        for name in self.packages:
            (self.root/f"Content/Real/{name}.uasset").write_bytes(b"fixture")
        self.report["assets"]=audit.scans(self.root)
        for key in ("Ward.exe", "Ward/Binaries/Win64/Ward-Win64-Shipping.exe", "Ward/Content/Paks/main.pak",
                    "Engine/Binaries/Win64/runtime.dll", "FaceCapture.cmd", "FaceTrack.py",
                    "Ward/Saved/Config/settings.ini", "Ward/Binaries/Win64/debug.PDB", "steam_appid.txt"):
            path = self.win/key
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(b"MZfixture" if key.endswith(".exe") else b"fixture")
        self.verify = Mock()

    def publish(self):
        return bundle.publish(self.root, self.stage, self.report, self.verify)

    def test_portable_archive(self):
        self.report.update(sourceCommit="a"*40, sourceWorkingTreeDirty=False)
        result = self.publish()
        self.verify.assert_called_once_with()
        archive = Path(result["archive"])
        self.assertEqual(archive.parent, self.builds/"1234")
        with zipfile.ZipFile(archive) as z:
            self.assertIsNone(z.testzip())
            self.assertEqual(set(z.namelist()), {
                "Windows/Ward.exe", "Windows/Ward/Binaries/Win64/Ward-Win64-Shipping.exe",
                "Windows/Engine/Binaries/Win64/runtime.dll", "Windows/Ward/Content/Paks/main.pak",
                "Windows/README-JA.txt"})
            instructions = z.read("Windows/README-JA.txt").decode("utf-8-sig")
            self.assertIn("1234", instructions)
            self.assertIn(self.report["sourceCommit"], instructions)
            self.assertIn("ゲームパッド", instructions)
            self.assertIn(r".\Ward.exe -WardHandheld", instructions)
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        self.assertEqual(result["sha256"], digest)
        self.assertEqual((archive.parent/(archive.name+".sha256")).read_text().split(), [digest, archive.name])
        data = json.loads((archive.parent/"Build.json").read_text(encoding="utf8"))
        self.assertTrue(data["visualReviewRequired"])
        self.assertEqual(data["sha256"], digest)
        self.assertEqual(data["assets"],self.report["assets"])
        self.assertEqual(data["generatedSHA256"],self.report["generatedSHA256"])
        self.assertEqual(data["profileUassetBytes"],dict.fromkeys(self.packages,7))
        self.assertEqual(data["sourceCommit"], self.report["sourceCommit"])
        self.assertIs(data["sourceWorkingTreeDirty"], False)
        self.assertNotIn(str(self.root), json.dumps(data))
        self.assertTrue((self.win/"FaceTrack.py").exists())

    def test_source_archive_records_unavailable_git_metadata(self):
        path = Path(self.publish()["archive"]).parent/"Build.json"
        data = json.loads(path.read_text(encoding="utf8"))
        self.assertIsNone(data["sourceCommit"])
        self.assertIsNone(data["sourceWorkingTreeDirty"])

    def test_previous_build_survives_and_partial_directory_is_cleaned(self):
        first = Path(self.publish()["archive"])
        original = first.read_bytes()
        with self.assertRaises(FileExistsError):
            self.publish()
        self.report["run"] = "1235"
        with patch.object(bundle.ZipFile, "write", side_effect=OSError("full")):
            with self.assertRaises(OSError):
                self.publish()
        self.verify.side_effect = RuntimeError("changed")
        with self.assertRaisesRegex(RuntimeError,"changed"):
            self.publish()
        self.assertEqual(first.read_bytes(),original)
        self.assertEqual(list(self.builds.iterdir()), [first.parent])

    def test_missing_payload(self):
        (self.win/"Ward/Content/Paks/main.pak").unlink()
        with self.assertRaisesRegex(RuntimeError, "Missing packaged"):
            self.publish()
        self.assertFalse(self.builds.exists())

    def test_missing_profiles_stop_before_zip(self):
        for name in self.packages:
            path=self.root/f"Content/Real/{name}.uasset"
            path.unlink()
            with self.assertRaisesRegex(RuntimeError,name):
                self.publish()
            path.write_bytes(b"fixture")
        self.report["assets"]["profiles"].pop()
        with self.assertRaisesRegex(RuntimeError,"artwork changed"):
            self.publish()
        (self.root/"Art/WardMenV1.png").unlink()
        with self.assertRaisesRegex(FileNotFoundError,"WardMenV1.png"):
            self.publish()
        self.assertFalse(self.builds.exists())

    def test_corrupt_archive_not_published(self):
        with patch.object(bundle.ZipFile, "testzip", return_value="bad"):
            with self.assertRaisesRegex(RuntimeError,"CRC"):
                self.publish()
        self.assertEqual(list(self.builds.iterdir()), [])

    def test_entry_point(self):
        cmd = (bundle.Release.ROOT/"BuildTest59.cmd").read_text(encoding="utf8")
        self.assertIn("VerifyGraphics59.cmd", cmd)
        self.assertNotIn("--cloud", cmd)
        self.assertNotIn("--steam", cmd)


if __name__=="__main__":
    unittest.main()
