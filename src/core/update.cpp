// RB-Files: versions, release files and checksums for updating. (MIT)
#include "update.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace rbfiles {

std::vector<int> versionNumbers(const std::string &version)
{
    std::vector<int> out;
    size_t i = 0;
    if (i < version.size() && (version[i] == 'v' || version[i] == 'V')) ++i;
    while (i < version.size() && std::isdigit(static_cast<unsigned char>(version[i]))) {
        long n = 0;
        while (i < version.size() && std::isdigit(static_cast<unsigned char>(version[i]))) {
            n = std::min(n * 10 + (version[i] - '0'), 1000000000L);
            ++i;
        }
        out.push_back(int(n));
        if (i + 1 < version.size() && version[i] == '.' && std::isdigit(static_cast<unsigned char>(version[i + 1]))) ++i;
        else break;
    }
    return out;
}

int compareVersions(const std::string &a, const std::string &b)
{
    const auto x = versionNumbers(a), y = versionNumbers(b);
    for (size_t i = 0; i < std::max(x.size(), y.size()); ++i) {
        const int p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0;
        if (p != q) return p < q ? -1 : 1;
    }
    return 0;
}

std::string updateAsset(InstallKind kind, const std::string &version)
{
    std::string v = version;
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    switch (kind) {
    case InstallKind::WindowsInstaller: return "rb-files-" + v + "-windows-x64-setup.exe";
    case InstallKind::MacApp: return "rb-files-" + v + "-macos.dmg";
    default: return {};
    }
}

std::string checksumFor(const std::string &sums, const std::string &name)
{
    std::istringstream in(sums);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t sp = line.find_first_of(" \t");
        if (sp != 64) continue;   // a SHA-256 is 64 hex digits
        std::string hash = line.substr(0, 64);
        if (!std::all_of(hash.begin(), hash.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)); })) continue;
        size_t n = line.find_first_not_of(" \t", sp);
        if (n == std::string::npos) continue;
        if (line[n] == '*') ++n;   // binary mode
        if (line.substr(n) == name) {
            std::transform(hash.begin(), hash.end(), hash.begin(), [](char c) { return char(std::tolower(static_cast<unsigned char>(c))); });
            return hash;
        }
    }
    return {};
}

} // namespace rbfiles
