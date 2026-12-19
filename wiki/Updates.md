# Updates

RB-Files checks for new versions itself. What it does next depends on how you installed it.

| How you installed it | What happens |
|---|---|
| The Windows installer (`…-windows-x64-setup.exe`) | It downloads the new version in the background and installs it when you close RB-Files. |
| The Mac app, in Applications | The same. If RB-Files can't write to where it is, it opens the release page instead. |
| The Arch package (`pacman -S rb-files`) | It tells you, and **Update now** opens a terminal with `sudo pacman -Syu`. pacman does the rest. |
| The Windows zip, the Linux tarball, or built yourself | It tells you, and **Open the download** goes to the release page. |

## How it checks

- Once a day at most, a few seconds after RB-Files starts, it asks GitHub for the newest release of
  [Edx-X11/RB-Files](https://github.com/Edx-X11/RB-Files/releases/latest). Nothing else is sent:
  no ID, no usage numbers. A copy you build yourself (numbered `0.1`, where releases are `0.1.N`)
  doesn't check on its own; **Check for updates now** still works.
- A newer version shows a bar at the top with **What's new** (the release notes), a button for the
  next step, and ✕ to hide it until the next version.
- **Every download is checked.** RB-Files downloads the release's `SHA256SUMS` and only keeps the
  installer or disk image if its SHA-256 matches. Anything else is thrown away and nothing is
  installed; the status bar says why.
- The download is kept in your cache folder, so it isn't downloaded twice.

## Installing

- **When you close RB-Files**, if a new version is ready, it installs it. On Windows the installer
  runs silently for you alone or for everyone, the same way it was first installed. On macOS the new
  app replaces the old one in Applications.
- **Restart and update** installs it now and opens RB-Files again.

## Turning it off

More → **Updates**:

- **Check for updates now**
- **Check once a day**: untick to stop checking.
- **Download new versions and install them when RB-Files closes**: untick to only be told. (Only
  shown when RB-Files can install itself.)
- The last line says how this copy is updated.

## From a terminal

```sh
rb-files --check-updates                  # prints what's new and stops; exit 0 = up to date, 10 = new version, 1 = couldn't check
rb-files --check-updates --install-update # downloads, checks and installs it (Windows installer and Mac app)
```

`--update-feed URL` (or `RBFILES_UPDATE_FEED`) points it at another release description, which is
how CI tests a whole update from 0.1.0 to 0.2.0 on Windows, including a download with the wrong
checksum that must not be installed.

## Packagers

Build with `-DRBFILES_PACKAGED=pacman` (or your package manager's name) and RB-Files leaves updates
to it. Copies under `/usr` are treated the same way.
