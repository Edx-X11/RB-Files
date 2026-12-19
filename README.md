<p align="center"><img src="docs/rb-files-icon.png" alt="RB-Files icon" width="96"></p>

<h1 align="center">RB-Files</h1>

<p align="center">A file manager for Linux, Windows, macOS and RBI OS, themed with <a href="https://github.com/Edx-X11/E_DX-Rose">E_DX Rose</a>.<br>
It checks <a href="https://rbicrate.etworks.xyz/">.rbicrate</a> archives the moment you select them, knows RBI's own files, and opens <a href="https://term.etworks.xyz/">RB-Term</a> where you are.</p>

<p align="center">
<a href="https://github.com/Edx-X11/RB-Files/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Edx-X11/RB-Files?style=for-the-badge&labelColor=160c12&color=e7a3ad&label=download"></a>
<a href="https://github.com/Edx-X11/RB-Files/actions/workflows/ci.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/Edx-X11/RB-Files/ci.yml?branch=main&style=for-the-badge&labelColor=160c12&color=8fd6a5&label=build"></a>
<a href="https://files.etworks.xyz/"><img alt="Website" src="https://img.shields.io/badge/website-files.etworks.xyz-e7a3ad?style=for-the-badge&labelColor=160c12"></a>
<a href="https://github.com/Edx-X11/RB-Files/wiki"><img alt="Wiki" src="https://img.shields.io/badge/wiki-read%20me-f3c1c9?style=for-the-badge&labelColor=160c12"></a>
<a href="LICENSE"><img alt="Licence" src="https://img.shields.io/badge/licence-MIT-b9a0f0?style=for-the-badge&labelColor=160c12"></a>
</p>

<p align="center"><b><a href="https://files.etworks.xyz/">files.etworks.xyz</a></b></p>

![RB-Files in Rose: places on the left, a folder of files, and a crate verified in the info panel](docs/screenshot-rose.png)

<p align="center"><img src="docs/screenshot-tampered.png" alt="A crate that was changed after sealing, with each problem listed" width="49%"> <img src="docs/screenshot-dawn.png" alt="RB-Files in Rose Dawn" width="49%"></p>

<sub>Screenshots from CI, taken on every change: Arch Linux, <a href="docs/screenshot-windows.png">Windows</a> and <a href="docs/screenshot-macos.png">macOS</a>.</sub>

## Download

Get the newest version from **[Releases](https://github.com/Edx-X11/RB-Files/releases/latest)**. Every push to `main` that passes its tests makes one.

| System | File | How |
|---|---|---|
| Windows 10 and 11 | `rb-files-…-windows-x64-setup.exe` | Installs for you alone (no admin needed) or for everyone. Adds RB-Files to the Start menu and, if you tick it, **Open in RB-Files** to Explorer's right-click menu. Uninstall from Settings → Apps. |
| Windows, without installing | `rb-files-…-windows-x64.zip` | Unzip anywhere and run `rb-files.exe`. Qt is included. |
| macOS 12 or newer | `rb-files-…-macos.dmg` | One app for Apple silicon and Intel: drag RB-Files to Applications. It isn't notarised by Apple yet, so the first time, open it, then go to System Settings → Privacy & Security → **Open Anyway**. |
| Arch Linux and CachyOS | from the [RBI packages](https://packages.etworks.xyz/) | Add the repo once, then `sudo pacman -S rb-files`. |
| Arch Linux and CachyOS, by hand | `rb-files-…-x86_64.pkg.tar.zst` | `sudo pacman -U rb-files-…-x86_64.pkg.tar.zst` |
| Any Linux | `rb-files-…-source.tar.gz` | [Build it](#build) with CMake and Qt 6. |

Every release lists a `SHA256SUMS` file to check downloads with. Windows and macOS ask once before opening an app that isn't signed with a paid certificate.

## What it does

- **Places, pinned folders, drives and the bin** on the left (right-click any folder: **Pin to the sidebar**); a path bar of clickable folders you can also type in (Ctrl+L).
- **How full each drive is**: every drive has a bar and the space left under its name, turning pink past 90%. Hover for the exact numbers and the file system. Plugging in a drive or mounting a share shows up within 20 seconds.
- **Network drives** in their own section: SMB/Windows shares, NFS, SSHFS, WebDAV and rclone mounts, shares opened in KDE or GNOME (shown as "media on nas"), mapped drives on Windows and shares in `/Volumes` on macOS.
- **Updates**: once a day RB-Files asks GitHub for the newest release. With the Windows installer or the Mac app it downloads it in the background, checks it against the release's `SHA256SUMS`, and installs it when you close RB-Files (or now, with **Restart and update**). Arch packages are left to pacman. More → Updates turns either part off. See [Updates](https://github.com/Edx-X11/RB-Files/wiki/Updates).
- **Tabs** (Ctrl+T, or middle-click a folder), reopened next time.
- **Icons or details** (Ctrl+1, Ctrl+2), with thumbnails of pictures in the icon view (made in the background and shared with other apps through the freedesktop thumbnail cache), find-as-you-type (Ctrl+F), hidden files (Ctrl+H), and an info panel with sizes, dates, and previews of pictures and text (F11).
- **Crates, checked.** Select a `.rbicrate` and RB-Files reads it the way the [.rbicrate spec](https://github.com/Edx-X11/rbicrate/blob/main/spec/SPEC.md) says a reader must: every file's SHA-256 and size, files missing or slipped in, unsafe paths. It shows the crate's name, kind, author and tags, and either **Verified** or exactly what changed.
- **Unpack and extract**: **Unpack here** for crates (checked first; a changed crate only if you say so) and **Extract here** for zips. Nothing is overwritten, and no path can climb out of the folder.
- **Copy, cut, paste and drag** files and folders, with progress. Copies never overwrite: you get `notes (copy).txt`. Delete moves to the bin; Shift+Delete deletes for good, after asking.
- **RBI built in**: F4 opens RB-Term in the folder you're in, `.rbis` scripts run in RB-Term, crates open in [RBI Crate](https://github.com/Edx-X11/rbicrate) and documents in [EDX Quill](https://github.com/Edx-X11/EDX-Quill).
- **The same look everywhere**: the [RBiPlane](https://github.com/Edx-X11/RBiPlaneDE) icons are built in, in Rose by night and Rose Dawn by day.

The [wiki](https://github.com/Edx-X11/RB-Files/wiki) has the full guide: [crates](https://github.com/Edx-X11/RB-Files/wiki/Crates), [working with files](https://github.com/Edx-X11/RB-Files/wiki/Working-With-Files), [RBI integration](https://github.com/Edx-X11/RB-Files/wiki/RBI-Integration), [updates](https://github.com/Edx-X11/RB-Files/wiki/Updates) and [shortcuts](https://github.com/Edx-X11/RB-Files/wiki/Keyboard-Shortcuts).

## Build

Needs CMake 3.21, a C++20 compiler and Qt 6.4 or newer (Widgets and Svg).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/rb-files
```

Arch Linux and CachyOS: `sudo pacman -S cmake qt6-base qt6-svg`. Windows: Visual Studio 2022 and Qt 6
(MSVC 64-bit), then `windeployqt rb-files.exe`; `packaging/windows/rb-files.iss` makes the installer with
Inno Setup 6. macOS: Xcode's command-line tools and Qt 6.9 or newer; the build is `RB-Files.app`, and
`macdeployqt RB-Files.app` makes it self-contained.

The core (`src/core`) has no Qt and no zlib: its own DEFLATE decoder, SHA-256, ZIP and JSON readers, the crate checks and safe unpacking, tested against RBI Crate's good and tampered sample crates. CI builds the window on Arch Linux, Windows and macOS (one app for Apple silicon and Intel), installs and uninstalls the Windows installer, opens a demo folder with a crate selected in Rose and Rose Dawn, and checks the screenshots.

## Part of RBI OS

RB-Files is the file manager of [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) and [RBI OS](https://github.com/Edx-X11/RBI-OS-), alongside [RB-Term](https://github.com/Edx-X11/-RB-Term). Everything installs together from the [RBI packages](https://packages.etworks.xyz/) with `sudo pacman -S rbi-desktop`.

## Licence

MIT. The RBiPlane icons come from [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) (MIT); the colours from [E_DX Rose](https://github.com/Edx-X11/E_DX-Rose) (MIT). Made by [Maddie/Matta (E_DX)](https://maddie.etworks.xyz/) for RBIndustries.
