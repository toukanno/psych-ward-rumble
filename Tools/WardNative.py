"""Compile extracted Ward tests outside the checkout with an available C++17 compiler."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

TOOLS = Path(__file__).resolve().parent
SOURCE = TOOLS.parent / "Source" / "Ward"


def check_cases(test, unit, expected):
    # Windows の通常の端末には Visual Studio の cl.exe が PATH にない場合がある。
    compiler = next((shutil.which(name) for name in ("c++", "g++", "clang++", "cl")
                     if shutil.which(name)), None)
    if os.name == "nt" and not compiler:
        test.skipTest("No C++17 compiler on PATH. Run in a Visual Studio Developer Command Prompt.")
    test.assertIsNotNone(compiler, "A C++17 compiler is required for the native Ward tests.")
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "WardCases.cpp"
        exe = Path(tmp) / ("cases.exe" if os.name == "nt" else "cases")
        source.write_text(unit, encoding="utf8")
        if Path(compiler).stem.lower() == "cl":
            args = ["/std:c++17", "/EHsc", "/utf-8", f"/I{TOOLS}", f"/I{SOURCE}", str(source), f"/Fe:{exe}"]
        else:
            args = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic", "-I", str(TOOLS),
                    "-I", str(SOURCE), str(source), "-o", str(exe)]
        subprocess.run([compiler, *args], cwd=tmp, check=True, timeout=100)
        result = subprocess.run([str(exe)], cwd=tmp, text=True, stdout=subprocess.PIPE, timeout=30)
        test.assertEqual(result.returncode, 0, result.stdout)
        test.assertCountEqual(result.stdout.splitlines(), [f"{label}=1" for label in expected])
