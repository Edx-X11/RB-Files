// RB-Files: checks .rbicrate archives the way the .rbicrate v1.0 spec (section 5) says a reader
// must: the mimetype header, the manifest, every file's SHA-256 and size, missing and untracked
// files, and unsafe paths. Earlier rbi crates (application/vnd.rbi.crate) are read too. (MIT)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace rbfiles {

struct CrateIssue {
    enum class Kind { BadHeader, BadManifest, UnsafePath, MissingEntry, UntrackedEntry, HashMismatch, SizeMismatch, Unreadable };
    Kind kind;
    std::string path;      // the file it's about, if any
    std::string detail;
    static const char *code(Kind k);   // MISSING_ENTRY and so on, as the spec names them
};

struct CrateFile {
    std::string path;      // relative to files/
    uint64_t size = 0;
    std::string sha256;
    bool ok = false;       // present, right size, right hash
};

struct CrateReport {
    bool isCrate = false;          // it's a ZIP with an RBI crate manifest
    bool legacy = false;           // the format before v1.0
    bool verified = false;         // every check passed
    std::string specVersion, kind, id, name, description, created, author, tool;
    std::vector<std::string> tags;
    std::vector<CrateFile> files;
    uint64_t totalSize = 0;
    std::vector<CrateIssue> issues;
    std::string error;             // why it couldn't be read at all
};

// True if the first bytes are the .rbicrate magic: "mimetypeapplication/x-rbicrate" at offset 30.
bool hasCrateMagic(const uint8_t *data, size_t size);

CrateReport verifyCrate(const std::string &path, uint64_t maxUnpacked = 4ull << 30);
CrateReport verifyCrateBytes(std::vector<uint8_t> bytes, uint64_t maxUnpacked = 4ull << 30);

} // namespace rbfiles
