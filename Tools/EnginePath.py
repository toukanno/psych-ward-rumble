"""Resolve the exact Unreal Engine version declared in Ward.uproject."""
import argparse
import json
import os
from pathlib import Path
import sys

PROJECT = Path(__file__).resolve().parents[1] / "Ward.uproject"
SUPPORTED = {"5.8", "5.9"}
REQUIRED = (
    "Build/BatchFiles/Build.bat",
    "Build/BatchFiles/RunUAT.bat",
    "Binaries/Win64/UnrealEditor.exe",
    "Binaries/Win64/UnrealEditor-Cmd.exe",
)


def project_version(project=PROJECT):
    try:
        version = json.loads(Path(project).read_text(encoding="utf-8-sig"))["EngineAssociation"]
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise RuntimeError(f"Ward.uproject の EngineAssociation を確認できません: {project}") from error
    if not isinstance(version, str) or version not in SUPPORTED:
        raise RuntimeError(f"未対応の EngineAssociation: {version!r}（5.8 または 5.9）")
    return version


def read_engine_version(root):
    file = Path(root) / "Build/Build.version"
    try:
        version = json.loads(file.read_text(encoding="utf-8-sig"))
        parts = tuple(version[key] for key in ("MajorVersion", "MinorVersion", "PatchVersion"))
        if any(type(part) is not int or part < 0 for part in parts):
            raise ValueError("invalid version number")
        return parts
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise RuntimeError(f"Engine Build.version が不明または不正です: {file}") from error


def find_engine(project=PROJECT, env=None):
    desired = project_version(project)
    env = os.environ if env is None else env
    explicit = env.get("WARD_ENGINE")
    paths = [explicit] if explicit else []
    if not explicit:
        launcher = Path(env.get("ProgramData", "C:/ProgramData")) / "Epic/UnrealEngineLauncher/LauncherInstalled.dat"
        try:
            entries = json.loads(launcher.read_text(encoding="utf-8-sig"))["InstallationList"]
            paths.extend(entry["InstallLocation"] for entry in entries
                         if isinstance(entry, dict) and entry.get("AppName") == f"UE_{desired}"
                         and isinstance(entry.get("InstallLocation"), str) and entry["InstallLocation"])
        except (OSError, ValueError, KeyError, TypeError):
            pass
        paths.append(str(Path(env.get("ProgramFiles", "C:/Program Files")) / "Epic Games" / f"UE_{desired}"))
        # The new Epic launcher also offers a per-user install outside Program Files.
        if env.get("USERPROFILE"):
            paths.append(str(Path(env["USERPROFILE"]) / "Epic Games" / f"UE_{desired}"))
        if os.name == 'nt' and env is os.environ:
            paths.extend(str(Path(base) / f"UE_{desired}") for base in
                         ("D:/Epic Games", "D:/Program Files/Epic Games", "D:/"))
    details = []
    visited = set()
    for path in paths:
        for root in (Path(path) / "Engine", Path(path)):
            root = root.resolve()
            if root in visited or not root.is_dir():
                continue
            visited.add(root)
            if not (root / "Build").is_dir():
                continue
            try:
                actual = read_engine_version(root)
            except RuntimeError as error:
                details.append(str(error))
                continue
            if f"{actual[0]}.{actual[1]}" != desired:
                details.append(f"{root}: UE {'.'.join(map(str, actual))} は指定版 {desired} と不一致")
                continue
            missing = [name for name in REQUIRED if not (root / name).is_file()]
            if missing:
                details.append(f"{root}: 不足ファイル {', '.join(missing)}")
                continue
            return root
    hint = " / ".join(details) or "エンジンが見つかりません"
    raise RuntimeError(f"UE {desired}: {hint}。WARD_ENGINE に対応する Engine の絶対パスを指定してください。")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--project-version", action="store_true", help="show Ward.uproject version, without an engine")
    args = parser.parse_args()
    try:
        print(project_version() if args.project_version else find_engine())
    except RuntimeError as error:
        print(error, file=sys.stderr)
        raise SystemExit(1)
