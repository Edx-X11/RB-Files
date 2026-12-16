// RB-Files: unpacking. (MIT)
#include "unpack.h"
#include "crate.h"
#include "zip.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace rbfiles {

// paths in archives and from the app are UTF-8
static fs::path upath(const std::string &s) { return fs::path(std::u8string(s.begin(), s.end())); }

bool safeRelativePath(const std::string &p)
{
    if (p.empty() || p[0] == '/' || p[0] == '\\' || p.find('\\') != std::string::npos) return false;
    if (p.size() > 1 && p[1] == ':') return false;
    size_t start = 0;
    while (start <= p.size()) {
        size_t end = p.find('/', start);
        if (end == std::string::npos) end = p.size();
        const std::string part = p.substr(start, end - start);
        if (part == ".." || part == ".") return false;
        start = end + 1;
    }
    return true;
}

namespace {

UnpackResult unpackEntries(const ZipReader &zip, const std::string &prefix, const std::string &destDir, const UnpackProgress &progress,
                           uint64_t maxTotal)
{
    UnpackResult r;
    const fs::path dest = upath(destDir);
    std::error_code ec;
    if (!fs::is_directory(dest, ec)) {
        r.error = "the folder to unpack into isn't there";
        return r;
    }
    // check everything first, so a bad archive writes nothing
    uint64_t total = 0;
    std::vector<const ZipEntry *> todo;
    for (const ZipEntry &e : zip.entries()) {
        if (e.name.rfind(prefix, 0) != 0) continue;
        std::string rel = e.name.substr(prefix.size());
        if (rel.empty()) continue;
        if (rel.back() == '/') rel.pop_back();
        if (!safeRelativePath(rel)) {
            r.error = "\"" + e.name + "\" could escape the folder, so nothing was unpacked";
            return r;
        }
        if (fs::exists(dest / upath(rel), ec) && !e.isDirectory()) {
            r.error = "\"" + rel + "\" is already there, so nothing was unpacked";
            return r;
        }
        total += e.size;
        todo.push_back(&e);
    }
    if (total > maxTotal) {
        r.error = "it would unpack to more than the size limit";
        return r;
    }
    uint64_t done = 0;
    auto undo = [&] {
        for (auto it = r.written.rbegin(); it != r.written.rend(); ++it) fs::remove(dest / upath(*it), ec);
        r.written.clear();
    };
    for (const ZipEntry *e : todo) {
        std::string rel = e->name.substr(prefix.size());
        if (e->isDirectory()) {
            rel.pop_back();
            fs::create_directories(dest / upath(rel), ec);
            continue;
        }
        const fs::path out = dest / upath(rel);
        fs::create_directories(out.parent_path(), ec);
        auto data = zip.read(*e, maxTotal);
        if (!data) {
            undo();
            r.error = zip.error();
            return r;
        }
        std::ofstream f(out, std::ios::binary);
        if (!f || !f.write(reinterpret_cast<const char *>(data->data()), std::streamsize(data->size()))) {
            undo();
            r.error = "couldn't write \"" + rel + "\"";
            return r;
        }
        f.close();
        r.written.push_back(rel);
        done += e->size;
        if (progress && !progress(done, total)) {
            undo();
            r.error = "stopped";
            return r;
        }
    }
    r.ok = true;
    return r;
}

} // namespace

UnpackResult unpackZip(const std::string &zipPath, const std::string &destDir, const UnpackProgress &progress, uint64_t maxTotal)
{
    ZipReader zip;
    if (!zip.open(zipPath)) return {false, {}, zip.error()};
    return unpackEntries(zip, "", destDir, progress, maxTotal);
}

UnpackResult unpackCrate(const std::string &cratePath, const std::string &destDir, bool evenIfChanged, const UnpackProgress &progress,
                         uint64_t maxTotal)
{
    ZipReader zip;
    if (!zip.open(cratePath)) return {false, {}, zip.error()};
    const CrateReport report = verifyCrateBytes(zip.bytes(), maxTotal);
    if (!report.isCrate) return {false, {}, report.error.empty() ? "it isn't an RBI crate" : report.error};
    if (!report.verified && !evenIfChanged)
        return {false, {}, "the crate has changed since it was sealed (" + std::to_string(report.issues.size()) + " problems), so it wasn't unpacked"};
    for (const auto &i : report.issues)
        if (i.kind == CrateIssue::Kind::UnsafePath) return {false, {}, "a path in the crate could escape the folder, so nothing was unpacked"};
    return unpackEntries(zip, "files/", destDir, progress, maxTotal);
}

} // namespace rbfiles
