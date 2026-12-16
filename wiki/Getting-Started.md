# Getting Started

## Install

**Windows 10 and 11:** download `rb-files-<version>-windows-x64.zip` from the
[latest release](https://github.com/Edx-X11/RB-Files/releases), unzip it anywhere and run
`rb-files.exe`. Put RB-Term's folder next to it (or RB-Term on your PATH) and **Open RB-Term here**
uses it; otherwise it opens Windows Terminal or the command prompt.

**Arch Linux and CachyOS:** add the [RBI package repository](https://packages.etworks.xyz/), then

```sh
sudo pacman -S rb-files
```

Or install the release's package by hand (`sudo pacman -U rb-files-<version>-1-x86_64.pkg.tar.zst`),
or build it from the release's `PKGBUILD` with `makepkg -si`.

**Other Linux:** build it from source; see [[Building and Testing]].

## Find your way round

- **Left:** places (Home, Desktop, Documents, Downloads, Pictures, Music, Videos, the bin) and
  drives. Click one to go there.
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
