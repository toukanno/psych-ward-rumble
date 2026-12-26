"""Verify the source, QA contracts and task ledger used in the unified 5.9 branch."""
import json
from pathlib import Path
import re
import tempfile
import unittest

import OfflineGraphicsLoop
import Release
import VisualQA
import GraphicsReview

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Source/Ward"


class Integration(unittest.TestCase):
    def test_project_version_and_sources(self):
        project = json.loads((ROOT/"Ward.uproject").read_text(encoding="utf8"))
        self.assertEqual(project["EngineAssociation"], "5.9")
        for plugin in ("GeometryScripting", "EditorScriptingUtilities"):
            entry = next(p for p in project["Plugins"] if p["Name"] == plugin)
            self.assertTrue(entry["Enabled"])
            self.assertEqual(entry["TargetAllowList"], ["Editor"])
        self.assertTrue({"HairStrands","RigLogic","ProceduralMeshComponent"} <=
                        {p["Name"] for p in project["Plugins"] if p["Enabled"]})
        for path in OfflineGraphicsLoop.source_paths(ROOT):
            source = path.read_text(encoding="utf-8-sig")
            self.assertNotRegex(source, r'(?m)^(?:<{7} |>{7} |={7}$)', str(path))
            if path.suffix in {".cpp",".h",".inl"} and SOURCE in path.parents:
                for header in re.findall(r'^#include "([^"]+\.inl)"',source,re.M):
                    self.assertTrue((SOURCE/header).is_file(),header)

    def test_character_assets_stay_in_sync(self):
        import VerifyGraphics59
        game=(SOURCE/"WardMode.cpp").read_text(encoding="utf8")
        build=(ROOT/"Build.cmd").read_text(encoding="utf8")
        portrait=(ROOT/"Tools/Portrait.py").read_text(encoding="utf8")
        for text in (game,build,portrait,(ROOT/"Tools/SkinPreview.py").read_text(encoding="utf8")):
            self.assertIn("M_WardFaceSeamV4_",text)
        for i in range(6):
            self.assertIn("M_WardFaceSeamV4_"+str(i),VerifyGraphics59.REAL)
        for text in (game,build,(ROOT/"Tools/Surfaces.py").read_text(encoding="utf8")):
            self.assertIn("M_WardCollarV2_",text)
        for i in range(3):
            self.assertIn("M_WardCollarV2_"+str(i),VerifyGraphics59.REAL)
        groom=(SOURCE/"WardHair.inl").read_text(encoding="utf8")
        updated={"M_Cornea_V2","MisakiBob_V2","Hair6_V2"}
        updated.update(f"Hair{i}_V2" for i in range(5))
        updated.update(f"M_Fibre{i}_V2" for i in range(6))
        required=re.search(r'set "WARD_PORTRAITS=([^"]+)"',build)
        self.assertIsNotNone(required)
        self.assertEqual(set(required.group(1).split()),updated)
        self.assertEqual(build.count("%WARD_PORTRAITS%"),2)
        self.assertTrue(updated.issubset(VerifyGraphics59.REAL))
        self.assertTrue({name[:-3] for name in updated}.isdisjoint(VerifyGraphics59.REAL))
        self.assertIn("Hair6_V2",portrait)
        self.assertIn("M_Cornea_V2.M_Cornea_V2",game)
        self.assertIn("WardGroomName(HairStyle)",game)
        self.assertIn("WardGroomName(Style)",groom)
        for name in ("Hair%d_V2","MisakiBob_V2"):
            self.assertIn(name,groom)
        self.assertEqual(game.count("F.CollarUV, F.DetailUV, F.FaceMasks,"),2)
        self.assertIn("WardSidePart",game)

    def test_ledger_and_evidence_rules(self):
        states=OfflineGraphicsLoop.ledger(ROOT)
        self.assertEqual(sum(states.values()),200)
        text=(ROOT/"GRAPHICS_TASKS.md").read_text(encoding="utf8")
        for state,count in states.items():
            self.assertIn(f"{state}={count}",text)
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            p=root/"GRAPHICS_TASKS.md"
            for bad in (text+"\n| 001 | 重複 | BASE | 再掲 |",text.replace("| 001 |","| XXX |",1),
                        re.sub(r'(?m)^\| 001 .*$',"| 001 | 証拠なし | DONE | 仮 |",text)):
                p.write_text(bad,encoding="utf8")
                with self.assertRaises(RuntimeError):OfflineGraphicsLoop.ledger(root)

    def test_detached_evidence_and_stale_counts_fail(self):
        text=(ROOT/"GRAPHICS_TASKS.md").read_text(encoding="utf8")
        for bad in (re.sub(r"SOURCE=\d+","SOURCE=999",text,count=1),
                    text.replace("`WardMode.cpp`","`MissingWardGame.cpp`",1)):
            self.assertNotEqual(bad,text)
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp)
                (root/"GRAPHICS_TASKS.md").write_text(bad,encoding="utf8")
                from unittest.mock import patch
                with patch.object(OfflineGraphicsLoop,"source_paths",return_value=OfflineGraphicsLoop.source_paths(ROOT)):
                    with self.assertRaises(RuntimeError):
                        OfflineGraphicsLoop.ledger(root)

    def test_projected_portraits_keep_correct_uvs_after_animation(self):
        game=(SOURCE/"WardMode.cpp").read_text(encoding="utf8")
        qa=(SOURCE/"VisualQA.inl").read_text(encoding="utf8")
        self.assertIn("if (!P.ProfileUV)",qa)
        self.assertIn("F.FaceMasks.Add({0., Photo.Side})",game)
        for field in ("P.DetailUV[Index]","P.CollarUV[Index]","P.FaceMasks[Index]"):
            self.assertIn(field,qa)
        for name in ("WardPortraitAtlas","WardBackTexture"):
            self.assertIn(name,game)
            self.assertIn(name,(ROOT/"Tools/Women.py").read_text(encoding="utf8"))
        self.assertEqual(game.count('#include "PortraitUV.inl"'),1)

    def test_wardtest_case_contract(self):
        src=(SOURCE/"QA.inl").read_text(encoding="utf8")
        runtime=set(re.findall(r'Check\(TEXT\("([^"]+)"\)',src))
        runtime.update("UniqueSlotRole"+str(i) for i in range(3))
        self.assertEqual(runtime,Release.REQUIRED)

    def test_comic_capture_names_match_the_game(self):
        source=(SOURCE/"ComedyQA.inl").read_text(encoding="utf8")
        names=re.search(r'\bNames\s*\[\s*\d*\s*\]\s*=\s*\{([^}]+)\}',source)
        self.assertIsNotNone(names)
        captures=tuple(re.findall(r'TEXT\("([^"]+)"\)',names.group(1)))
        self.assertEqual(captures,Release.COMIC_SHOTS)
        self.assertEqual(len(set(captures)),6)
        self.assertEqual(Release.GAMEPLAY_SHOTS[-6:],captures)
        self.assertEqual(len(set(Release.GAMEPLAY_SHOTS)),26)

    def test_five_render_suites(self):
        self.assertEqual(len(VisualQA.expected()),216)
        expected=dict(VisualQA=216,EnvironmentQA=28,PoseQA=90,FacilityQA=16,HandQA=36)
        self.assertEqual(set(expected),set(GraphicsReview.SUITES))
        cpp=(SOURCE/"WardMode.cpp").read_text(encoding="utf8")
        for suite,n in expected.items():
            self.assertIn(f'TEXT("Ward{suite}")',cpp)
            file=suite if suite in ("FacilityQA","HandQA") else "VisualQA"
            source=(SOURCE/f"{file}.inl").read_text(encoding="utf8")
            self.assertIn(f'TEXT("{suite}Complete.txt")',source)
            self.assertIn(f'TEXT("{n}\\n")',source)

    def test_review_pair_ignores_exposure_but_keeps_camera(self):
        row=dict(file="neck.png",view="front",exposure={"mean":90})
        self.assertTrue(GraphicsReview.same_view(row,dict(row,exposure={"mean":103})))
        self.assertFalse(GraphicsReview.same_view(row,dict(row,view="rear")))


if __name__=="__main__":
    unittest.main()
