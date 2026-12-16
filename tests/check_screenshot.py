#!/usr/bin/env python3
"""Checks RB-Files' screenshots from CI and prints them into the log (half size, base64).

    tests/check_screenshot.py picture.png [more.png ...]

A screenshot passes if it isn't blank and shows the window's E_DX Rose colours: the frame, the
file view's background, the panel surface and the accent (the crate's "Verified" line).
"""
import base64
import io
import os
import sys

from PIL import Image, ImageStat

ROSE = [(0x0f, 0x08, 0x0c), (0x16, 0x0c, 0x12), (0x24, 0x13, 0x1b), (0xe7, 0xa3, 0xad)]
DAWN = [(0xef, 0xe2, 0xe5), (0xfb, 0xf4, 0xf5), (0xf5, 0xe9, 0xec), (0x9e, 0x47, 0x5c)]

failed = False
for path in sys.argv[1:]:
    img = Image.open(path).convert("RGB")
    spread = max(ImageStat.Stat(img).stddev)
    present = {c for _, c in (img.getcolors(1 << 22) or [])}

    def near(target, tol=6):
        return any(all(abs(c[i] - target[i]) <= tol for i in range(3)) for c in present)

    want = DAWN if "dawn" in os.path.basename(path) else ROSE
    found = [near(t) for t in want]
    ok = spread > 8 and all(found[:3]) and found[3]
    print("%s %s: %dx%d, %d colours, contrast %.1f, palette colours found %d of %d %s"
          % ("ok  " if ok else "FAIL", path, img.width, img.height, len(present), spread, sum(found), len(found), found))
    failed |= not ok
    scale = 1 if os.environ.get("SCREENSHOT_FULL") else 2   # full size for the README pictures
    small = img.resize((img.width // scale, img.height // scale), Image.LANCZOS)
    buf = io.BytesIO()
    small.save(buf, "PNG", optimize=True)
    data = base64.b64encode(buf.getvalue()).decode()
    print("SCREENSHOT %s BEGIN" % os.path.basename(path))
    for i in range(0, len(data), 4000):
        print(data[i:i + 4000])
    print("SCREENSHOT %s END" % os.path.basename(path))
sys.exit(1 if failed else 0)
