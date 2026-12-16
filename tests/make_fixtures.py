#!/usr/bin/env python3
"""Makes the ZIP and crate fixtures in tests/data that core_tests reads. Run it again only to
change them: they're committed, so the tests don't need Python. (harborlight*.rbicrate are the
samples from Edx-X11/rbicrate.)"""
import hashlib
import io
import json
import random
import struct
import zipfile
import zlib
from pathlib import Path

DATA = Path(__file__).resolve().parent / "data"
random.seed(1234)

text = ("RBIndustries makes RBI OS, RBiPlaneDE, RB-Term and RB-Files in E_DX Rose. " * 40).encode()
words = " ".join(random.choice(["rose", "glass", "plane", "kernel", "crate", "script", "terminal", "files", "dawn", "dusk"])
                 for _ in range(4000)).encode()
noise = bytes(random.getrandbits(8) for _ in range(5000))

# zips.zip: the same data stored, deflated at every level, and in a sub-folder
with zipfile.ZipFile(DATA / "zips.zip", "w") as z:
    z.writestr(zipfile.ZipInfo("stored.txt"), text, compress_type=zipfile.ZIP_STORED)
    for level in (1, 6, 9):
        z.writestr("text-%d.txt" % level, text, compress_type=zipfile.ZIP_DEFLATED, compresslevel=level)
    z.writestr("words.txt", words, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    z.writestr("noise.bin", noise, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("empty.txt", b"", compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("folder/", b"")
    z.writestr("folder/small.txt", b"hi", compress_type=zipfile.ZIP_DEFLATED)
    z.comment = b"made by tests/make_fixtures.py"

# One deflate stream with a fixed-Huffman block: zlib picks fixed codes for short input
fixed = zlib.compressobj(9, zlib.DEFLATED, -15)
raw = fixed.compress(b"abcabcabcabc hello hello") + fixed.flush()
(DATA / "fixed.deflate").write_bytes(raw)

# legacy.rbicrate: the format before v1.0 (application/vnd.rbi.crate, files[] with bytes)
payload = {"readme.txt": b"An earlier crate.\n", "sub/data.bin": bytes(range(256))}
manifest = {"format": "rbi-crate", "formatVersion": 2, "label": "Old crate", "packedBy": "rbi 2.2",
            "packedAt": "2026-01-02T03:04:05Z",
            "files": [{"path": p, "sha256": hashlib.sha256(b).hexdigest(), "bytes": len(b)} for p, b in payload.items()]}
with zipfile.ZipFile(DATA / "legacy.rbicrate", "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), b"application/vnd.rbi.crate", compress_type=zipfile.ZIP_STORED)
    z.writestr("rbi-crate.json", json.dumps(manifest), compress_type=zipfile.ZIP_DEFLATED)
    for p, b in payload.items():
        z.writestr("files/" + p, b, compress_type=zipfile.ZIP_DEFLATED)

# unsafe.rbicrate: a v1.0 crate whose manifest and archive both hold a path that climbs out
good = b"fine\n"
manifest = {"specVersion": "1.0", "kind": "generic", "id": "00000000-0000-4000-8000-000000000000", "name": "Unsafe",
            "created": "2026-01-01T00:00:00Z",
            "entries": [{"path": "files/ok.txt", "size": len(good), "sha256": hashlib.sha256(good).hexdigest()},
                        {"path": "files/../escape.txt", "size": 1, "sha256": "0" * 64}]}
with zipfile.ZipFile(DATA / "unsafe.rbicrate", "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), b"application/x-rbicrate", compress_type=zipfile.ZIP_STORED)
    z.writestr("rbi-crate.json", json.dumps(manifest), compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("files/ok.txt", good)
    z.writestr("files/../escape.txt", b"x")

(DATA / "expected.json").write_text(json.dumps({
    "text_sha256": hashlib.sha256(text).hexdigest(), "words_sha256": hashlib.sha256(words).hexdigest(),
    "noise_sha256": hashlib.sha256(noise).hexdigest(), "text_size": len(text), "words_size": len(words),
}, indent=1) + "\n")
print("made", sorted(p.name for p in DATA.iterdir()))
