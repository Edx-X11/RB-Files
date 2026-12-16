# Crates

A `.rbicrate` is a ZIP archive with a manifest, `rbi-crate.json`, that lists every file inside with
its size and SHA-256 ([the spec](https://github.com/Edx-X11/rbicrate/blob/main/spec/SPEC.md)).
Select one in RB-Files and the info panel checks it, in the background, the way the spec's
section 5 says a reader must:

1. **The header.** `mimetype` must be the first file, stored (not compressed), with no extra bytes,
   saying `application/x-rbicrate`. That makes the first bytes of every crate the same signature.
2. **The manifest.** It must be valid JSON with `specVersion`, `kind`, `id`, `name`, `created` and
   `entries`, and every entry's path must start with `files/`.
3. **Every file.** Each is unpacked and its SHA-256 and size compared with the manifest.
4. **Completeness.** Files the manifest lists that aren't there, and files that are there that it
   doesn't list.
5. **Safety.** Paths that could climb out of the folder they'd be unpacked into (`..`, `/` at the
   start, drive letters) are refused, and so are crates that would unpack to more than 4 GB.

If everything passes you see **✓ Verified: all N files match their SHA-256**. If not,
**✗ Changed since it was sealed**, with a line for each problem:

| Code | Means |
| --- | --- |
| `HASH_MISMATCH` | a file's contents changed after the crate was sealed |
| `SIZE_MISMATCH` | a file is a different size from the one the manifest says |
| `MISSING_ENTRY` | the manifest lists a file that isn't in the archive |
| `UNTRACKED_ENTRY` | a file is in the archive but not in the manifest (slipped in afterwards) |
| `UNSAFE_PATH` | a path could escape the folder it's unpacked into |
| `BAD_HEADER` | the `mimetype` entry isn't as the spec requires |
| `BAD_MANIFEST` | `rbi-crate.json` is missing fields or isn't valid |
| `UNREADABLE` | a file couldn't be unpacked (damaged, or a compression RB-Files can't read) |

The panel also shows the crate's name, kind (`quill-doc`, `project-archive`, `mc-backup`,
`rice-pack`, `vrc-bundle` or `generic`), how many files are intact, its size, who made it, when it
was sealed and its tags.

**Earlier crates** (from rbi 2.x and EDX Quill before the v1.0 spec, `application/vnd.rbi.crate`)
are checked too, with the same hash, completeness and path checks, and marked "an earlier rbi
crate".

## Unpacking

Right-click a crate and choose **Unpack here (checked first)**. RB-Files checks the crate again, then
unpacks the files from its `files/` folder into a new folder beside it, named after the crate (or
"name (copy)" if that's taken). As the spec requires, a crate that has changed since it was sealed
isn't unpacked unless you say so: RB-Files asks, and Cancel is the default. A crate with a path that
could escape the folder is never unpacked. If anything goes wrong, or you press Stop, the new folder
is removed.

With [RBI Crate](https://github.com/Edx-X11/rbicrate) installed, **Open in RBI Crate** opens the
crate there, to look inside, unpack or re-seal it. RB-Files never changes crates.
