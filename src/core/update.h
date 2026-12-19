// RB-Files: the parts of updating that need no Qt: comparing versions, picking the right download for this kind of
// install, and reading a release's SHA256SUMS. (MIT)
#pragma once

#include <string>
#include <vector>

namespace rbfiles {

// "0.1.17", "v0.1.17", "0.1.17-ci": the numbers at the front. Empty if there are none (a "dev" build).
std::vector<int> versionNumbers(const std::string &version);
// -1, 0 or 1, as a is older than, the same as, or newer than b. Missing numbers count as 0 (0.1 == 0.1.0).
int compareVersions(const std::string &a, const std::string &b);

// How RB-Files was installed decides how it updates.
enum class InstallKind {
    WindowsInstaller,   // by rb-files-…-windows-x64-setup.exe: run the new setup
    WindowsPortable,    // unzipped somewhere: show the download
    MacApp,             // RB-Files.app: swap in the new app from the .dmg
    PackageManager,     // pacman and the like: they update it
    Source              // built by hand: show the download
};

// The release file this kind of install updates from, or "" if it doesn't update itself.
std::string updateAsset(InstallKind kind, const std::string &version);

// The SHA-256 a SHA256SUMS file gives for `name` ("hash  name" or "hash *name"), lowercase; "" if it isn't listed.
std::string checksumFor(const std::string &sums, const std::string &name);

} // namespace rbfiles
