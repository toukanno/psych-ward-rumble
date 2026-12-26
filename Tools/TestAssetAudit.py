import tempfile
import unittest
import re
import runpy
from pathlib import Path
from unittest.mock import MagicMock, patch
from PIL import Image
import AssetAudit


class Sources(unittest.TestCase):
    def test_size_and_missing_asset(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(AssetAudit,"DIMENSIONS",{"Scan0":(16,20)}), \
                patch.object(AssetAudit, "PROFILE_DIMENSIONS", {}):
            folder=Path(tmp)/"Art"
            folder.mkdir()
            path=folder/"Scan0.png"
            with self.assertRaises(FileNotFoundError): AssetAudit.scans(Path(tmp))
            Image.new("RGB",(16,20)).save(path)
            self.assertEqual(AssetAudit.scans(Path(tmp))["level0RGBA8Bytes"],1280)
            Image.new("RGB",(20,16)).save(path)
            with self.assertRaisesRegex(ValueError,"UV layout"): AssetAudit.scans(Path(tmp))

    def test_profile_sources(self):
        names = {"WardMenV1", "WardMenV2", "WardWomenV1"}
        self.assertEqual(AssetAudit.PROFILE_DIMENSIONS, {name: (1254, 1254) for name in names})
        with tempfile.TemporaryDirectory() as tmp, patch.object(AssetAudit, "DIMENSIONS", {}):
            root = Path(tmp)
            (root / "Art").mkdir()
            for name in names:
                Image.new("RGB", (1254,1254)).save(root / "Art" / (name + ".png"))
            report = AssetAudit.scans(root)
            self.assertEqual(report["scans"], [])
            self.assertEqual({row["asset"] for row in report["profiles"]}, names)
            self.assertEqual(report["level0RGBA8Bytes"], 3 * 1254 * 1254 * 4)
            Image.new("RGB", (1254,1253)).save(root / "Art/WardWomenV1.png")
            with self.assertRaisesRegex(ValueError, "WardWomenV1.png"):
                AssetAudit.scans(root)
            Image.new("RGBA", (1254,1254)).save(root / "Art/WardWomenV1.png")
            with self.assertRaisesRegex(ValueError, "RGB portrait"):
                AssetAudit.scans(root)

    def test_fallback_materials_use_existing_v4_atlases(self):
        import VerifyGraphics59 as verify
        build = (AssetAudit.ROOT / "Build.cmd").read_text(encoding="utf8")
        materials = re.search(r'set "WARD_FALLBACK_MATERIALS=([^"]+)"', build)[1].split()
        self.assertEqual(materials,[f"M_WardWomenBodyV1_{i}" for i in range(3)])
        self.assertEqual(materials,AssetAudit.FALLBACK_MATERIALS)
        self.assertEqual(AssetAudit.FACE_MATERIALS,[f"M_WardFaceSeamV4_{i}" for i in range(6)])
        self.assertTrue(set(materials+AssetAudit.FACE_MATERIALS).issubset(verify.REAL))
        self.assertFalse(any(name.startswith("M_WardWomenFace") for name in verify.REAL))
        self.assertLess(build.index(r"Art\%%i.png"),build.index("Build.bat"))
        before,after=build.split("if defined WARD_FALLBACK (")
        self.assertIn("Surfaces.py",before)
        self.assertIn("%WARD_FALLBACK_MATERIALS%",before)
        self.assertLess(after.index("Women.py"),after.index("%WARD_FALLBACK_MATERIALS%"))
        self.assertEqual(build.count("Women.py"),1)
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            (root/"Content/Real").mkdir(parents=True)
            names=verify.PROFILES+AssetAudit.FACE_MATERIALS+materials
            for name in names:
                path=root/"Content/Real"/(name+".uasset")
                path.touch()
                with self.assertRaisesRegex(RuntimeError,name):
                    AssetAudit.profile_packages(root)
                path.write_bytes(b"fixture")
            self.assertEqual(AssetAudit.profile_packages(root),dict.fromkeys(names,7))

    def test_profile_import_and_rebuild(self):
        import VerifyGraphics59 as verify
        build = (AssetAudit.ROOT / "Build.cmd").read_text(encoding="utf8")
        names = re.search(r'set "WARD_PROFILE_TEXTURES=([^"]+)"', build).group(1).split()
        self.assertEqual(set(names), set(verify.PROFILES))
        for phase in build.split("if defined WARD_REFRESH ("):
            self.assertIn("%WARD_PROFILE_TEXTURES%", phase)
        for name in names:
            self.assertIn(name, verify.REAL)
            self.assertNotIn("M_" + name, verify.REAL)

        # 旧版の素材一式がある場合に、横顔のテクスチャだけが追加されることを検査する。
        editor = MagicMock()
        tools = editor.AssetToolsHelpers.get_asset_tools.return_value
        assets = {"/Game/Real/" + name: object() for name in verify.REAL if name not in names}
        editor.EditorAssetLibrary.does_asset_exist.side_effect = assets.__contains__
        editor.load_asset.side_effect = assets.get
        editor.AssetImportTask.side_effect = MagicMock
        def add(tasks):
            task, = tasks
            path = Path(task.filename)
            self.assertEqual(path.parent.name, "Art")
            self.assertEqual(path.suffix, ".png")
            assets[task.destination_path + "/" + path.stem] = MagicMock()
        tools.import_asset_tasks.side_effect = add
        with tempfile.TemporaryDirectory() as tmp, patch.dict("sys.modules", unreal=editor):
            editor.Paths.project_dir.return_value = tmp
            (Path(tmp) / "Tools").mkdir()
            for script in ("Head.py", "Portrait.py", "Atmosphere.py"):
                (Path(tmp) / "Tools" / script).touch()
            for _ in range(2):
                runpy.run_path(str(AssetAudit.ROOT / "Tools/Surfaces.py"))
        tools.create_asset.assert_not_called()
        self.assertEqual(tools.import_asset_tasks.call_count, 3)
        for name in names:
            tex = assets["/Game/Real/" + name]
            tex.set_editor_property.assert_any_call("never_stream", True)
            editor.EditorAssetLibrary.save_loaded_asset.assert_any_call(tex, False)

    def test_unavailable_is_not_zero(self):
        data=("Setting,Value\nr.Nanite,unavailable\nr.Nanite.ProjectEnabled,0\n"
             "r.TextureStreaming,1\nr.Streaming.PoolSize,-1\nr.MotionBlurQuality,2\nr.EyeAdaptationQuality,2\n")
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"report.csv"
            path.write_text(data,encoding="utf-8-sig")
            result=AssetAudit.render_info(path)
            self.assertIsNone(result["r.Nanite"])
            self.assertEqual(result["r.Nanite.ProjectEnabled"],0)
            for text in (data+"r.Nanite,1\n",data.replace("r.Nanite,unavailable\n",""),data.replace("unavailable","NaN")):
                path.write_text(text)
                with self.assertRaises(ValueError): AssetAudit.render_info(path)


if __name__=="__main__":
    unittest.main()
