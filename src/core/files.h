// RB-Files: small helpers the window uses, kept free of Qt so they're tested on their own. (MIT)
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace rbfiles {

// 0 bytes, 512 bytes, 1.5 KB, 12 MB, 3.2 GB (1 KB = 1000 bytes, as KDE and macOS show them)
std::string humanSize(uint64_t bytes);

// What RB-Files calls RBI's own file types, or empty for everything else (the desktop's MIME
// database names those): "RBIScript script", "RBI crate", "EDX Quill document"...
std::string rbiKind(const std::string &fileName);

// The icon name for RBI's own file types, matching the RBiPlane icon theme and freedesktop.
std::string rbiIconName(const std::string &fileName);

// A name for a copy that doesn't clash: "notes.txt" -> "notes (copy).txt", "notes (copy 2).txt"...
// Directories ("photos") and dotfiles (".bashrc") keep the whole name before " (copy)".
std::string copyName(const std::string &fileName, const std::function<bool(const std::string &)> &exists);

// True for names a file can't have on Windows or Linux: empty, ".", "..", or with / \ : * ? " < > |
// or control characters (Windows refuses those, so RB-Files does everywhere).
bool badFileName(const std::string &name, std::string *why = nullptr);

} // namespace rbfiles
