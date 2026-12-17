#!/usr/bin/env python3
"""Checks RB-Files made a freedesktop thumbnail for a picture (see .github/workflows/ci.yml).

    tests/check_thumbnails.py ~/.cache/thumbnails/normal picture.png

The file must be named after the MD5 of the picture's file:// URI, be at most 128 pixels, and carry
Thumb::URI and Thumb::MTime, so other apps (Dolphin, GNOME Files...) can use it too.
"""
import hashlib
import os
import sys
import urllib.parse

from PIL import Image

cache, picture = sys.argv[1], os.path.abspath(sys.argv[2])
uri = "file://" + urllib.parse.quote(picture)
name = hashlib.md5(uri.encode()).hexdigest() + ".png"
path = os.path.join(cache, name)
problems = []


def need(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        problems.append(what)


need(os.path.isfile(path), "a thumbnail named for %s (%s)" % (uri, name))
if os.path.isfile(path):
    img = Image.open(path)
    need(max(img.size) <= 128, "it's at most 128 pixels (%dx%d)" % img.size)
    need(img.text.get("Thumb::URI") == uri, "Thumb::URI is the picture's URI (%r)" % img.text.get("Thumb::URI"))
    need(img.text.get("Thumb::MTime") == str(int(os.stat(picture).st_mtime)), "Thumb::MTime matches the picture")
    need(oct(os.stat(path).st_mode & 0o777) == "0o600", "only you can read it (%s)" % oct(os.stat(path).st_mode & 0o777))
sys.exit(1 if problems else 0)
