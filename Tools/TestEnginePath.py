"""Exercise UE discovery without launching the editor."""
import json, os, tempfile, unittest
from pathlib import Path
from unittest.mock import patch
from EnginePath import PROJECT, find_engine

class InstalledBuild(unittest.TestCase):
    def setUp(self):
        folder=tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base=Path(folder.name)
        self.engine=self.base/'テスト Epic Games'/'UE_5.9'/'Engine'
        for f in ['Build/BatchFiles/Build.bat','Build/BatchFiles/RunUAT.bat',
                  'Binaries/Win64/UnrealEditor-Cmd.exe','Binaries/Win64/UnrealEditor.exe']:
            path=self.engine/f
            path.parent.mkdir(exist_ok=True,parents=True)
            path.touch()
        self.version=self.engine/'Build/Build.version'
        self.set_version(9)
        env=patch.dict(os.environ,WARD_ENGINE=str(self.engine),ProgramData=str(self.base))
        env.start()
        self.addCleanup(env.stop)

    def set_version(self,minor):
        self.version.write_text(json.dumps(dict(MajorVersion=5,MinorVersion=minor,PatchVersion=1)))

    def test_project(self):
        self.assertEqual(json.loads(PROJECT.read_text())['EngineAssociation'],'5.9')
        for cmd in ['Build','Package','MakeCast','Play']:
            script=(PROJECT.parent/(cmd+'.cmd')).read_text()
            self.assertIn('EnginePath.py',script)
            self.assertNotIn('UE_5.8',script)

    def test_explicit(self):
        for root in [self.engine,self.engine.parent]:
            os.environ['WARD_ENGINE']=str(root)
            self.assertEqual(find_engine(),self.engine.resolve())

    def test_wrong_engine(self):
        for v in [7,8,10]:
            self.set_version(v)
            with self.assertRaises(RuntimeError):find_engine()

    def test_corrupt_version(self):
        self.version.write_bytes(b'broken')
        with self.assertRaises(RuntimeError):find_engine()

    def test_partial(self):
        (self.engine/'Build/BatchFiles/RunUAT.bat').unlink()
        with self.assertRaises(RuntimeError):find_engine()

    def test_epic(self):
        del os.environ['WARD_ENGINE']
        manifest=self.base/'Epic/UnrealEngineLauncher/LauncherInstalled.dat'
        manifest.parent.mkdir(parents=True)
        manifest.write_text(json.dumps(dict(InstallationList=[
            dict(AppName='UE_5.8',InstallLocation=str(self.base)),
            dict(AppName='UE_5.9',InstallLocation=str(self.engine.parent))])),encoding='utf-8-sig')
        self.assertEqual(find_engine(),self.engine.resolve())
if __name__=='__main__':unittest.main()
