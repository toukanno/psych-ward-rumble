"""Engine discovery regression tests use synthetic directories, no installed UE."""
import json
from pathlib import Path
import tempfile
import unittest
from EnginePath import find_engine, project_version, read_engine_version, REQUIRED


class EngineDiscovery(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.project = self.root / "Ward.uproject"
        self.env = {"ProgramData": str(self.root / "Data"), "ProgramFiles": str(self.root / "Programs")}
        self.set_project("5.9")

    def set_project(self, version):
        self.project.write_text(json.dumps({"EngineAssociation": version}), encoding="utf8")

    def fake_engine(self, location, minor, patch=1):
        engine = location / "Engine"
        for name in REQUIRED:
            p = engine / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.touch()
        (engine / "Build/Build.version").write_text(json.dumps({
            "MajorVersion": 5, "MinorVersion": minor, "PatchVersion": patch
        }))
        return engine.resolve()

    def launcher(self, entries):
        p = Path(self.env["ProgramData"]) / "Epic/UnrealEngineLauncher/LauncherInstalled.dat"
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(json.dumps({"InstallationList": entries}), encoding="utf8")

    def test_project_entry_points(self):
        from EnginePath import PROJECT
        self.assertEqual(project_version(), '5.9')
        for script in ('Build', 'Package', 'MakeCast', 'Play'):
            text = (PROJECT.parent / (script + '.cmd')).read_text()
            self.assertIn('EnginePath.py', text)
            self.assertNotIn('UE_5.8', text)
        text = (PROJECT.parent / 'Migrate59.cmd').read_text()
        self.assertIn('--rebuild-cast --compare-rhi', text)
        self.assertNotIn('--cloud', text)

    def test_exact_explicit_and_engine_directory(self):
        root = self.root / "Other Disk" / "UE_5.9"
        engine = self.fake_engine(root, 9, 2)
        for value in (root, engine):
            self.assertEqual(find_engine(self.project, {**self.env, "WARD_ENGINE": str(value)}), engine)
        self.assertEqual(read_engine_version(engine), (5, 9, 2))

    def test_material_builds_allow_rendering(self):
        from EnginePath import PROJECT
        lines = (PROJECT.parent / "Build.cmd").read_text().lower().splitlines()
        for script in ("surfaces.py", "women.py"):
            command, = [line for line in lines if script in line and "-run=pythonscript" in line]
            self.assertIn("-allowcommandletrendering", command.split())
            self.assertNotIn("-nullrhi", command.split())

    def test_wrong_explicit_version_does_not_fall_back(self):
        old = self.fake_engine(self.root / "Old", 8)
        self.fake_engine(Path(self.env["ProgramFiles"]) / "Epic Games/UE_5.9", 9)
        with self.assertRaisesRegex(RuntimeError, "不一致"):
            find_engine(self.project, {**self.env, "WARD_ENGINE": str(old)})

    def test_5_8_project_still_selects_5_8(self):
        self.set_project("5.8")
        old = self.fake_engine(self.root / "Old", 8)
        new = self.fake_engine(self.root / "New", 9)
        self.launcher([{"AppName": "UE_5.9", "InstallLocation": str(new.parent)},
                       {"AppName": "UE_5.8", "InstallLocation": str(old.parent)}])
        self.assertEqual(find_engine(self.project, self.env), old)

    def test_5_9_launcher_entry(self):
        new = self.fake_engine(self.root / "Custom", 9)
        self.launcher([{"AppName": "UE_5.9", "InstallLocation": str(new.parent)}])
        self.assertEqual(find_engine(self.project, self.env), new)

    def test_per_user_install_without_launcher_manifest(self):
        profile = self.root / "Ward Player"
        env = {**self.env, "USERPROFILE": str(profile)}
        engine = self.fake_engine(profile / "Epic Games/UE_5.9", 9, 0)
        self.assertEqual(find_engine(self.project, env), engine)
        self.set_project("5.8")
        with self.assertRaisesRegex(RuntimeError, "UE 5.8"):
            find_engine(self.project, env)

    def test_launcher_wrong_version_falls_back_to_exact_install(self):
        old = self.fake_engine(self.root / "Old", 8)
        new = self.fake_engine(Path(self.env["ProgramFiles"]) / "Epic Games/UE_5.9", 9)
        self.launcher([{"AppName": "UE_5.9", "InstallLocation": str(old.parent)}])
        self.assertEqual(find_engine(self.project, self.env), new)

    def test_missing_executable_is_rejected(self):
        engine = self.fake_engine(self.root / "Incomplete", 9)
        (engine / REQUIRED[2]).unlink()
        with self.assertRaisesRegex(RuntimeError, "不足ファイル"):
            find_engine(self.project, {**self.env, "WARD_ENGINE": str(engine)})

    def test_corrupt_or_missing_build_version(self):
        engine = self.fake_engine(self.root / "Unknown", 9)
        version = engine / "Build/Build.version"
        for data in ("not json", '{"MajorVersion":5,"MinorVersion":9,"PatchVersion":true}', None):
            if data is None:
                version.unlink()
            else:
                version.write_text(data)
            with self.assertRaisesRegex(RuntimeError, "Build.version"):
                find_engine(self.project, {**self.env, "WARD_ENGINE": str(engine)})

    def test_missing_or_unsupported_project_version(self):
        for v in ("5.7", "5.9-preview", None, []):
            self.set_project(v)
            with self.assertRaisesRegex(RuntimeError, "未対応"):
                project_version(self.project)
        self.project.write_text("broken")
        with self.assertRaisesRegex(RuntimeError, "EngineAssociation"):
            project_version(self.project)

    def test_no_engine(self):
        with self.assertRaisesRegex(RuntimeError, "UE 5.9"):
            find_engine(self.project, self.env)


if __name__ == "__main__":
    unittest.main()
