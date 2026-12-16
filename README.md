# RB-Files

A file manager for **Linux**, **Windows** and **RBI OS**, in E_DX Rose.

RB-Files is the file manager of [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) and RBI OS. It
browses your folders with the RBiPlane icons on any system, checks `.rbicrate` archives the moment
you select them, and opens [RB-Term](https://github.com/Edx-X11/-RB-Term) where you are.

- **Places, drives and the bin** on the left; a path bar you can click or type in (Ctrl+L)
- **Icons or details** (Ctrl+1, Ctrl+2), find in the folder (Ctrl+F), hidden files (Ctrl+H)
- **An info panel** with sizes, dates, picture and text previews (F11)
- **Crates, checked.** Select a `.rbicrate` and RB-Files reads it the way the
  [.rbicrate spec](https://github.com/Edx-X11/rbicrate/blob/main/spec/SPEC.md) says a reader must:
  every file's SHA-256 and size, files missing or slipped in, unsafe paths. It shows the crate's
  name, kind, author and tags, and exactly what changed
- **Extract here** for zips and **Unpack here** for crates, which are checked first and refused if
  they've changed, unless you say otherwise
- **RBI built in:** Open RB-Term here (F4), run `.rbis` scripts in RB-Term, open crates in RBI Crate
  and documents in EDX Quill
- **Copy, cut, paste and drag** files and folders, with progress; copies never overwrite: you get
  `notes (copy).txt`. Delete moves to the bin; Shift+Delete deletes for good, after asking
- **Rose by night, Rose Dawn by day**, following your system, with the
  [RBiPlane icons](https://plane.etworks.xyz/icons.html) built in

**Download:** every push to `main` makes a [release](https://github.com/Edx-X11/RB-Files/releases)
with a Windows zip, an Arch package and its PKGBUILD. On Arch and CachyOS it's also in the
[RBI package repository](https://packages.etworks.xyz/): `sudo pacman -S rb-files`.
**Guide:** [files.etworks.xyz](https://files.etworks.xyz/) and the [wiki](https://github.com/Edx-X11/RB-Files/wiki).

## Build

Needs CMake 3.21, a C++20 compiler and Qt 6.4 or newer (Widgets and Svg).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/rb-files
```

Arch Linux and CachyOS: `sudo pacman -S cmake qt6-base qt6-svg`. Windows: Visual Studio 2022 and Qt 6
(MSVC 64-bit), then `windeployqt rb-files.exe`.

The core (`src/core`) has no Qt and no zlib: its own DEFLATE decoder, SHA-256, ZIP and JSON readers
and the crate checks, tested by `tests/core_tests.cpp` against the RBI Crate samples.

## Licence

MIT. The RBiPlane icons come from [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) (MIT); the
colours from [E_DX Rose](https://github.com/Edx-X11/E_DX-Rose) (MIT). Made by
[Maddie/Matta (E_DX)](https://maddie.etworks.xyz/) for RBIndustries.
