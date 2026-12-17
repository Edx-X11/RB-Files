# Working With Files

## Copy, cut and paste

Ctrl+C copies what's selected and Ctrl+X cuts it; Ctrl+V pastes into the folder you're in.
RB-Files puts files on the clipboard the way Dolphin and GNOME Files do, so you can copy in one and
paste in another.

Copies never overwrite anything: if the folder already has a `notes.txt`, the copy is
`notes (copy).txt`, then `notes (copy 2).txt`. Archives keep their whole ending
(`backup (copy).tar.gz`). Copying keeps each file's permissions and modified date. A big copy shows
its progress, and **Stop** stops it without leaving half a file behind.

Moving within a drive is instant (a rename). Moving to another drive copies, then removes the
originals once the copy has worked.

## Dragging

Drag files onto a folder, or onto empty space for the folder you're in. Within a drive a drag
moves; to another drive it copies, as other file managers do. Hold **Ctrl** to copy, or **Shift**
to move across drives.

## The bin and deleting

**Delete** moves what's selected to the bin: the desktop's bin on Linux
(`~/.local/share/Trash`, shared with Dolphin and GNOME Files) and the Recycle Bin on Windows. Some
drives (network shares, some USB sticks) have no bin; RB-Files then says so, and nothing is lost.

**Shift+Delete** deletes for good, after asking. It can't be undone.

## Renaming and new things

F2 renames in place; Enter keeps the new name, Esc keeps the old one. A name can't be empty or
contain `/ \ : * ? " < > |`, or end in a space or a dot, so it works on Windows drives too.

**New folder** (Ctrl+Shift+N) and **New empty file** are in the menu and on right-click.

## Zips

Right-click a `.zip` (or `.jar`) and choose **Extract here**: everything in it goes into a new folder
beside it, named after it. Nothing already there is overwritten, and a zip with a path that could
climb out of that folder isn't extracted at all. `.rbicrate` files are unpacked the same way, after
they're checked; see [[Crates]].

## Hidden files

Ctrl+H shows and hides files whose names start with a dot (and Windows' hidden files). RB-Files
remembers your choice.

## Thumbnails

In the icon view, pictures (PNG, JPEG, GIF, WebP, BMP, SVG, TIFF and others, up to 64 MB) show a
small copy of themselves instead of an icon. They're made two at a time in the background, so a
folder of photos opens straight away and fills in as they're ready. Photos from a phone stand the
right way up.

On Linux the thumbnails go in `~/.cache/thumbnails/normal`, the shared cache from the freedesktop
spec, so RB-Files uses the ones Dolphin or GNOME Files already made, and they use RB-Files'. On
Windows and macOS RB-Files keeps the same kind of cache in its own cache folder. A thumbnail
remembers when its picture last changed, so an edited picture gets a new one.

Turn them off in the menu: **Show picture thumbnails**.
