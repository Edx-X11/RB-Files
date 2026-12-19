# Roadmap

## Done (0.1)

- places, drives and the bin; path bar; icons and details; find; hidden files
- info panel with picture and text previews
- `.rbicrate` checks by the v1.0 spec, and earlier crates, in a core with no Qt or zlib
- tabs (Ctrl+T, middle-click a folder), remembered between runs
- Extract here for zips and Unpack here for crates (only verified crates, unless you say otherwise)
- copy, cut, paste, drag, bin and delete, with progress and no overwriting
- Open RB-Term here, Run in RB-Term, Open in RBI Crate and EDX Quill
- Rose and Rose Dawn with the RBiPlane icons; CI on Linux and Windows with screenshots; releases
  with an Arch package, and in the RBI package repository
- macOS: a universal app (Apple silicon and Intel) in a .dmg, the Finder's keys, drives in /Volumes,
  folders dropped on the Dock icon, Terminal for "Open a terminal here"
- a Windows installer: per user or for everyone, Start menu, "Open in RB-Files" in Explorer
- picture thumbnails in the icon view, in the background, through the freedesktop thumbnail cache
- pinned folders in the sidebar
- how full each drive is, and a Network section (SMB, NFS, SSHFS, WebDAV, rclone, GVFS, mapped
  drives), rescanned in the background
- updates: a daily check, a background download checked against `SHA256SUMS`, installed on close
  or with Restart and update (Windows installer and Mac app); tested end to end on Windows in CI

## Next

- notarising the Mac app, and signing the Windows installer, once there's an Apple Developer ID and a
  code-signing certificate
- a split view (two folders side by side)
- look inside zips and crates as folders (extracting them is done)
- asking what to do when a pasted file has the same name (replace, keep both, skip)
- restoring from the bin
