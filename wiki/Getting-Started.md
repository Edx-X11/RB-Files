# Getting Started

## Install

**Windows 10 and 11:** download `rb-files-<version>-windows-x64-setup.exe` from the
[latest release](https://github.com/Edx-X11/RB-Files/releases) and run it. Choose **Only for me**
(no admin needed) or **For everyone**. It adds RB-Files to the Start menu, and if you tick it,
**Open in RB-Files** to Explorer's right-click menu for folders and drives (on Windows 11 it's under
**Show more options**). A new version installs over the old one; uninstall from Settings → Apps.
Rather not install? `rb-files-<version>-windows-x64.zip` runs from any folder.

With RB-Term installed the same way (or its folder next to RB-Files'), **Open RB-Term here** uses
it; otherwise it opens Windows Terminal or the command prompt.

**macOS 12 or newer:** download `rb-files-<version>-macos.dmg`, open it and drag RB-Files to
Applications. It's one app for Apple silicon and Intel Macs. Apple hasn't notarised it yet, so the
first time you open it macOS stops it: go to System Settings → Privacy & Security and press
**Open Anyway**. On a Mac:

- The keys are the Finder's: ⌘↑ up a folder, ⌘↓ open, ⌘⌫ move to the Bin, ⌥⌘⌫ delete for good,
  ⇧⌘. hidden files, ⇧⌘G go to a location, ⌘I the info panel, ⌘1 and ⌘2 icons or details.
- Drop a folder on RB-Files in the Dock to open it in a new tab.
- Drives in `/Volumes` show under Drives. The Bin shows if you give RB-Files Full Disk Access
  (System Settings → Privacy & Security); moving things to the Bin works either way.
- **Open a terminal here** opens Terminal in the folder (RB-Term doesn't run on macOS yet).

**Arch Linux and CachyOS:** add the [RBI package repository](https://packages.etworks.xyz/), then

```sh
sudo pacman -S rb-files
```

Or install the release's package by hand (`sudo pacman -U rb-files-<version>-1-x86_64.pkg.tar.zst`),
or build it from the release's `PKGBUILD` with `makepkg -si`.

**Other Linux:** build it from source; see [[Building and Testing]].

## Find your way round

- **Left:** places (Home, Desktop, Documents, Downloads, Pictures, Music, Videos, the bin), your
  pinned folders, your drives and network shares. Click one to go there; right-click for **Open in
  a new tab** or **Unpin**. To pin a folder, right-click it and choose **Pin to the sidebar**.
  Each drive and share shows a bar of how full it is and the space left (pink past 90%); hover for
  the exact sizes, the device and the file system. Shares (SMB, NFS, SSHFS, WebDAV, rclone, ones
  opened in your desktop's file dialogs, mapped drives on Windows) are under **Network**.
- **Top:** back, forward and up; the path bar, where each part is a button (click the empty end, or
  press Ctrl+L, to type a location; `~` means your home folder); Find, which narrows the folder to
  names containing what you type; icons or details; Open RB-Term here; the info panel; and the
  menu (new window, new folder, new empty file, hidden files, colours, about).
- **Middle:** the folder. Double-click or press Enter to open; right-click for everything else.
  Ctrl+T opens a new tab, and middle-clicking a folder opens it in one; the tab bar appears once
  there's more than one tab, and RB-Files reopens your tabs next time.
- **Right:** the info panel (F11): what's selected, its size and dates, a preview of pictures and
  text, and for crates, the full check. See [[Crates]].
- **Bottom:** how many folders and files, what's selected, and the space left on this drive.

## Keeping it up to date

RB-Files looks for a new version once a day. If you installed it with the Windows installer or the
Mac app, it downloads the new version in the background and installs it when you close RB-Files;
a bar at the top tells you, with **What's new** and **Restart and update**. Arch packages update
with `sudo pacman -Syu`. Everything is under More → Updates; [[Updates]] has the details.

## Starting it

```sh
rb-files                       # the tabs you had open last time (or your home folder)
rb-files ~/Projects            # a folder
rb-files ~/Downloads/notes.rbicrate   # the folder, with that file selected
rb-files ~/Projects ~/Downloads        # each in its own tab
rb-files --details --theme dawn .
```

`--theme` is `rose`, `dawn` or `auto` (the default: Rose when your system is dark, Rose Dawn when
it's light). The menu's **Colours** remembers your choice.
