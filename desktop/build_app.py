#!/usr/bin/env python3
"""
Build standalone ESPerdu Manager executable for Windows (.exe) or macOS (.app).
Usage:
    pip install -r desktop/requirements.txt
    python desktop/build_app.py
"""

import os
import platform
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENTRY = os.path.join(HERE, "esperdu_manager.py")

cmd = [
    sys.executable, "-m", "PyInstaller",
    "--noconfirm",
    "--windowed",
    "--name", "ESPerduManager",
    "--distpath", os.path.join(HERE, "dist"),
    "--workpath", os.path.join(HERE, "build"),
    "--specpath", HERE,
]

if platform.system() == "Windows":
    cmd.append("--onefile")

cmd.append(ENTRY)
print("Building standalone desktop app:", " ".join(cmd))
raise SystemExit(subprocess.call(cmd))
