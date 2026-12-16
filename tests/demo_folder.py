#!/usr/bin/env python3
"""Makes a folder for RB-Files' CI screenshots: folders, an RBIScript script, a picture, text,
and the good and tampered .rbicrate samples.

    python3 tests/demo_folder.py DIR
"""
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageDraw

here = Path(__file__).resolve().parent
d = Path(sys.argv[1])
d.mkdir(parents=True, exist_ok=True)
for name in ("Projects", "Screenshots", "VRChat", "Music"):
    (d / name).mkdir(exist_ok=True)
(d / "install.rbis").write_text('// RBIScript: set up a new machine\nlet apps = ["rb-term", "rb-files", "gromfetch"]\n'
                                'for app in apps {\n    print("Installing {app}")\n    sh("sudo pacman -S --needed {app}")\n}\n')
(d / "notes.txt").write_text("RB-Files checks .rbicrate files as you select them.\n")
(d / "build.log").write_text("[ ok ] built\n" * 20)
(d / "palette.json").write_text('{"name": "E_DX Rose", "accent": "#e7a3ad"}\n')
shutil.copy(here / "data/harborlight.rbicrate", d / "Harborlight notes.rbicrate")
shutil.copy(here / "data/harborlight-tampered.rbicrate", d / "Harborlight notes (changed).rbicrate")
img = Image.new("RGB", (640, 360), (22, 12, 18))
g = ImageDraw.Draw(img)
for i in range(12):
    g.rectangle([40 + i * 48, 300 - i * 20, 70 + i * 48, 320], fill=(231 - i * 6, 163 - i * 4, 173))
img.save(d / "sunset.png")
print("made", d)
