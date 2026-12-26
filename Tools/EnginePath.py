"""Resolve an installed 5.8 editor, including non-default Epic locations."""
from pathlib import Path
import os,json
def find_engine():
    explicit=os.getenv("WARD_ENGINE")
    paths=[explicit] if explicit else []
    if not explicit:
        try:
            file=Path(os.getenv("ProgramData","C:/ProgramData"))/"Epic/UnrealEngineLauncher/LauncherInstalled.dat"
            paths.extend(x["InstallLocation"] for x in json.loads(file.read_text(encoding="utf-8-sig"))["InstallationList"] if x.get("AppName")=="UE_5.8")
        except (OSError,ValueError,KeyError,TypeError):pass
        paths.append("C:/Program Files/Epic Games/UE_5.8")
    for path in paths:
        for root in [Path(path)/"Engine",Path(path)]:
            if all((root/f).is_file() for f in ["Build/BatchFiles/Build.bat","Binaries/Win64/UnrealEditor-Cmd.exe","Build/BatchFiles/RunUAT.bat"]):
                return root.resolve()
    raise RuntimeError("UE 5.8 が見つかりません。WARD_ENGINE に Engine の絶対パスを指定してください。")
if __name__=="__main__":print(find_engine())
