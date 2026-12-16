# RBI Integration

RB-Files knows RBI's own file types and the apps that go with them.

| File | RB-Files calls it | Right-click |
| --- | --- | --- |
| `*.rbis` | RBIScript script | **Run in RB-Term**: opens RB-Term in that folder running `rbis file.rbis` |
| `*.rbicrate` | RBI crate | checked in the info panel (see [[Crates]]); **Open in RBI Crate** |
| `*.quill.json`, `*.docx` | EDX Quill document | **Open in EDX Quill** |
| `rbi-kernel*.iso` | RBI Kernel disc image | |

Their icons are the RBiPlane ones (`text-x-rbiscript`, `application-x-rbicrate`, `edx-quill`,
`rbi-kernel`), the same as in Dolphin with RBiPlaneDE.

## Open RB-Term here

F4, the terminal button, or right-click on a folder. RB-Files starts
[RB-Term](https://term.etworks.xyz/) with `--workdir FOLDER`, so your shell opens right there. It
looks for RB-Term next to `rb-files` first, then on your PATH. Without RB-Term it opens `$TERMINAL`,
Konsole, GNOME Terminal or xterm on Linux, and Windows Terminal or the command prompt on Windows.

The **Run in RB-Term** and **Open in…** entries show only when that program is installed:
`rbis` ([RBIScript](https://script.etworks.xyz/)), `rbicrate` ([RBI Crate](https://github.com/Edx-X11/rbicrate))
and `edx-quill` ([EDX Quill](https://github.com/Edx-X11/EDX-Quill)). On Arch, all of them are in the
[RBI package repository](https://packages.etworks.xyz/) (`rbi-desktop` installs everything).
