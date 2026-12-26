"""Only use the engine version selected by Ward.uproject."""
from pathlib import Path
import os,json,sys

PROJECT=Path(__file__).resolve().parents[1]/'Ward.uproject'
def find_engine():
    version=json.loads(PROJECT.read_text(encoding='utf-8-sig'))['EngineAssociation']
    name='UE_'+version
    explicit=os.getenv('WARD_ENGINE')
    paths=[Path(explicit)] if explicit else []
    if not explicit:
        file=Path(os.getenv('ProgramData','C:/ProgramData'))/'Epic/UnrealEngineLauncher/LauncherInstalled.dat'
        try:
            installs=json.loads(file.read_text(encoding='utf-8-sig'))['InstallationList']
            paths.extend(Path(x['InstallLocation']) for x in installs if x.get('AppName')==name)
        except (OSError,ValueError,KeyError,TypeError):pass
        paths.extend(Path(base)/name for base in ['C:/Program Files/Epic Games','D:/Epic Games','D:/Program Files/Epic Games','D:/'])
    for path in paths:
        for root in (path/'Engine',path):
            try:
                metadata=json.loads((root/'Build/Build.version').read_text(encoding='utf-8-sig'))
                if f"{metadata['MajorVersion']}.{metadata['MinorVersion']}"!=version:continue
                if all((root/f).is_file() for f in ['Build/BatchFiles/Build.bat','Binaries/Win64/UnrealEditor-Cmd.exe','Binaries/Win64/UnrealEditor.exe','Build/BatchFiles/RunUAT.bat']):
                    return root.resolve()
            except (OSError,ValueError,KeyError,TypeError):pass
    raise RuntimeError(f'UE {version} が見つかりません。Epic Games Launcherで導入後、必要に応じて WARD_ENGINE に Engine のパスを指定してください。')
if __name__=='__main__':
    try:print(find_engine())
    except RuntimeError as error:sys.exit(str(error))
