# Building and Testing

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/rb-files
```

Needs CMake 3.21+, a C++20 compiler and Qt 6.4+ (Widgets and Svg).

| System | Packages |
| --- | --- |
| Arch, CachyOS | `cmake ninja qt6-base qt6-svg` |
| Fedora | `cmake qt6-qtbase-devel qt6-qtsvg-devel` |
| Debian, Ubuntu | `cmake qt6-base-dev libqt6svg6-dev` |
| Windows | Visual Studio 2022 and Qt 6 (MSVC 64-bit); then `windeployqt rb-files.exe`. The installer: `iscc /DAppVersion=0.1.0 /DSourceDir=<folder> packaging\windows\rb-files.iss` (Inno Setup 6) |
| macOS 12+ | Xcode's command-line tools and Qt 6.9+ (6.8 asks for the AGL framework, which the newest SDK dropped). Add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for one app for both kinds of Mac; it builds `RB-Files.app`, and `macdeployqt` makes it self-contained |

`-DRBFILES_BUILD_APP=OFF` builds only the core and its tests, with no Qt.

## How it fits together

| Part | Files | |
| --- | --- | --- |
| DEFLATE | `src/core/inflate.*` | unpacks ZIP entries (RFC 1951), with a size limit against decompression bombs |
| SHA-256 | `src/core/sha256.*` | FIPS 180-4, streamed |
| ZIP | `src/core/zip.*` | the central directory (and ZIP64), stored and deflated entries, CRC-32 checks |
| JSON | `src/core/json.*` | a strict reader for manifests |
| Crates | `src/core/crate.*` | the .rbicrate v1.0 checks, and earlier crates |
| Unpacking | `src/core/unpack.*` | zips and crates into a folder: every path checked first, nothing overwritten, undone if stopped |
| Helpers | `src/core/files.*` | sizes, RBI file types, copy names, names Windows allows |
| Window | `src/app/` | Qt: the window, places, path bar, info panel, icons, file operations, theme |

The core has no Qt and no zlib, so it's tested on its own and builds anywhere.

## Tests

`tests/core_tests.cpp` (140 checks) runs the SHA-256 test vectors (including a million a's fed in
odd-sized pieces), a fixed-Huffman stream and hand-made stored blocks, a ZIP with stored entries,
every deflate level, random data, an empty file, a folder and a comment; JSON edge cases; and the
crate checks: RBI Crate's good and tampered samples, an earlier crate, a crate with a path that
climbs out, and a file renamed inside an archive; and unpacking, which must refuse the tampered and
unsafe crates, never overwrite, and leave nothing behind when stopped. `tests/make_fixtures.py` made the test archives.

CI builds RB-Files on Arch Linux, Windows and macOS (a universal app, checked with `lipo`), runs the
tests, builds the Windows installer, installs it silently, starts the installed copy, uninstalls it and
checks nothing is left behind. Then it opens a demo folder
(`tests/demo_folder.py`) with a crate selected, in Rose and Rose Dawn, takes screenshots, and
checks they show the palette's colours and the crate's result (`tests/check_screenshot.py`).

## Icons and colours

`data/icons/` is a copy of the RBiPlane and RBiPlane-Dawn icon themes from
[RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) (the commit is in `data/icons/SOURCE_COMMIT`),
built into the program so it looks the same everywhere. `src/core/palettes.inc` is made from
`palette/edx-rose.json` by `tools/gen_palettes.py`; CI fails if they disagree. The toolbar's line
icons are drawn in code in the text colour, so they suit both themes.
