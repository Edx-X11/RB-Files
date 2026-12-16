// RB-Files: unpacking ZIP archives and .rbicrate files into a folder, safely: no path may climb
// out of the folder, nothing already there is overwritten, and a crate is unpacked only after it
// verifies (the .rbicrate spec's extraction rule), unless the caller says otherwise. (MIT)
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace rbfiles {

struct UnpackResult {
    bool ok = false;
    std::vector<std::string> written;   // paths of files made, relative to the folder
    std::string error;
};

// progress(bytesDone, bytesTotal) returns false to stop; what was written so far is removed.
using UnpackProgress = std::function<bool(uint64_t, uint64_t)>;

// Every file in the zip goes into destDir (which must exist and is usually new and empty).
UnpackResult unpackZip(const std::string &zipPath, const std::string &destDir, const UnpackProgress &progress = {},
                       uint64_t maxTotal = 8ull << 30);

// The crate's files/ go into destDir. Refuses a crate that doesn't verify unless evenIfChanged.
UnpackResult unpackCrate(const std::string &cratePath, const std::string &destDir, bool evenIfChanged = false,
                         const UnpackProgress &progress = {}, uint64_t maxTotal = 8ull << 30);

// True for a relative path with no "..", no leading slash or drive letter, no backslashes.
bool safeRelativePath(const std::string &path);

} // namespace rbfiles
