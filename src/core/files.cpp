// RB-Files: helpers. (MIT)
#include "files.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace rbfiles {
namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

bool endsWith(const std::string &s, const std::string &suffix)
{
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

std::string humanSize(uint64_t bytes)
{
    if (bytes == 1) return "1 byte";
    if (bytes < 1000) return std::to_string(bytes) + " bytes";
    const char *units[] = {"KB", "MB", "GB", "TB", "PB"};
    double v = double(bytes);
    int u = -1;
    while (v >= 1000 && u < 4) {
        v /= 1000;
        ++u;
    }
    char buf[32];
    if (v < 10) std::snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
    else std::snprintf(buf, sizeof buf, "%.0f %s", v, units[u]);
    std::string s = buf;
    // "1.0 KB" reads better as "1 KB"
    auto dot = s.find(".0 ");
    if (dot != std::string::npos) s.erase(dot, 2);
    return s;
}

std::string rbiKind(const std::string &fileName)
{
    const std::string n = lower(fileName);
    if (endsWith(n, ".rbis")) return "RBIScript script";
    if (endsWith(n, ".rbicrate")) return "RBI crate";
    if (endsWith(n, ".quill.json")) return "EDX Quill document";
    if (endsWith(n, ".rbiseed")) return "RBI Seedgen seed";
    if (n == "rbis.jar") return "RBIScript";
    if (n == "rbi.jar") return "RBIndustries Archive";
    if (endsWith(n, ".iso") && n.find("rbi-kernel") != std::string::npos) return "RBI Kernel disc image";
    return {};
}

std::string rbiIconName(const std::string &fileName)
{
    const std::string n = lower(fileName);
    if (endsWith(n, ".rbis")) return "text-x-rbiscript";
    if (endsWith(n, ".rbicrate")) return "application-x-rbicrate";
    if (endsWith(n, ".quill.json")) return "edx-quill";
    if (endsWith(n, ".iso") && n.find("rbi-kernel") != std::string::npos) return "rbi-kernel";
    return {};
}

std::string copyName(const std::string &fileName, const std::function<bool(const std::string &)> &exists)
{
    std::string stem = fileName, ext;
    auto dot = fileName.rfind('.');
    if (dot != std::string::npos && dot > 0) {
        // keep double extensions RBI and archives use together: .tar.gz, .quill.json
        for (const char *two : {".pkg.tar.zst", ".tar.gz", ".tar.xz", ".tar.zst", ".tar.bz2", ".quill.json"}) {
            if (endsWith(lower(fileName), two) && fileName.size() > std::char_traits<char>::length(two)) {
                dot = fileName.size() - std::char_traits<char>::length(two);
                break;
            }
        }
        stem = fileName.substr(0, dot);
        ext = fileName.substr(dot);
    }
    for (int n = 1;; ++n) {
        std::string candidate = stem + (n == 1 ? " (copy)" : " (copy " + std::to_string(n) + ")") + ext;
        if (!exists(candidate)) return candidate;
    }
}

bool badFileName(const std::string &name, std::string *why)
{
    auto no = [&](const char *reason) {
        if (why) *why = reason;
        return true;
    };
    if (name.empty()) return no("a name can't be empty");
    if (name == "." || name == "..") return no("that name is taken by the folder itself");
    for (unsigned char c : name) {
        if (c < 32) return no("a name can't have control characters in it");
        if (std::string("/\\:*?\"<>|").find(char(c)) != std::string::npos) return no("a name can't have / \\ : * ? \" < > or | in it");
    }
    if (name.back() == ' ' || name.back() == '.') return no("Windows can't use a name that ends in a space or a dot");
    return false;
}

} // namespace rbfiles
