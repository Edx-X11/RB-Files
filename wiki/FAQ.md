# FAQ

**Does RB-Files change my crates?**
No. It only reads them. To unpack or re-seal a crate, use RBI Crate.

**A crate says ✗ Changed. Is it dangerous?**
It means the crate isn't what was sealed: a file was edited, added or removed afterwards. It might
be harmless (someone edited a note) or not (something was slipped in). The issue list says exactly
which files. Don't run anything from a crate you didn't expect to change.

**Why are my icons RBiPlane even though I use another icon theme?**
RB-Files carries the RBiPlane icons so it looks the same on every system. Anything RBiPlane doesn't
draw comes from your own theme, then the system's icons.

**Can it open zip files?**
Not yet: it shows them, and opens them with whatever your system uses. Looking inside zips is on the
[[Roadmap]] (the ZIP reader is already there, for crates).

**Where are its settings?**
`~/.config/RBIndustries/RB-Files.conf` on Linux, and the registry under
`HKEY_CURRENT_USER\Software\RBIndustries\RB-Files` on Windows: colours, view, hidden files, the info
panel and the window's size.

**Does it work on macOS?**
It should build there, but it isn't tested on macOS yet.
