#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build the standalone Windows PC agent (BananaDeck-PC.exe) with PyInstaller.

The resulting exe bundles the Python runtime, psutil and the WinRT notification
projections, so end users do NOT need Python installed.
Build-machine requirements:
    pip install -r pc/requirements.txt pyinstaller

Usage:
    python tools/build_pc_exe.py
Output:
    build/BananaDeck-PC.exe
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "pc", "bananadeck_pc.py")
LHM_DIR = os.path.join(ROOT, "pc", "lhm")
ICON_PNG = os.path.join(ROOT, "device", "images", "BananaDeck.png")
BUILD = os.path.join(ROOT, "build")
FINAL = os.path.join(BUILD, "BananaDeck-PC.exe")


def make_icon() -> str | None:
    """Convert the app icon to a multi-size .ico for the exe (optional)."""
    try:
        from PIL import Image
    except Exception:
        return None
    if not os.path.isfile(ICON_PNG):
        return None
    ico = os.path.join(BUILD, "BananaDeck-PC.ico")
    try:
        im = Image.open(ICON_PNG).convert("RGBA")
        im.save(ico, format="ICO", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
        return ico
    except Exception:
        return None


def main() -> None:
    try:
        import PyInstaller  # noqa: F401
    except Exception:
        sys.exit("缺少 PyInstaller：请在构建机执行  pip install pyinstaller  （仅打包需要，用户端不需要）")
    if not os.path.isfile(SRC):
        sys.exit("找不到 %s" % SRC)
    os.makedirs(BUILD, exist_ok=True)
    # Fresh per-build dirs: avoids deleting stale pyi outputs (and works under
    # sandboxed shells where delete is restricted).
    tmp = tempfile.mkdtemp(prefix="pyi_build_", dir=BUILD)
    DIST_DIR = os.path.join(tmp, "dist")
    WORK_DIR = os.path.join(tmp, "work")
    SPEC_DIR = os.path.join(tmp, "spec")
    icon = make_icon()
    cmd = [
        sys.executable, "-m", "PyInstaller",
        "--noconfirm", "--clean", "--onefile", "--console",
        "--name", "BananaDeck-PC",
        "--distpath", DIST_DIR,
        "--workpath", WORK_DIR,
        "--specpath", SPEC_DIR,
    ]
    if icon:
        cmd += ["--icon", icon]
    # CPU temperature on Windows: pythonnet + LibreHardwareMonitorLib (bundled).
    if os.path.isdir(LHM_DIR):
        cmd += ["--add-data", LHM_DIR + os.pathsep + "lhm"]
    cmd += ["--hidden-import", "clr", "--collect-all", "pythonnet", "--collect-all", "clr_loader"]
    cmd += [SRC]
    print("PyInstaller:", " ".join(cmd[:6]), "...")
    subprocess.run(cmd, check=True, cwd=ROOT)
    built = os.path.join(DIST_DIR, "BananaDeck-PC.exe")
    if not os.path.isfile(built):
        sys.exit("PyInstaller 未生成 %s" % built)
    shutil.copy2(built, FINAL)
    shutil.rmtree(tmp, ignore_errors=True)
    print("wrote %s (%d bytes)" % (FINAL, os.path.getsize(FINAL)))


if __name__ == "__main__":
    main()
