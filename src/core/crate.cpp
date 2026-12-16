// RB-Files: .rbicrate verification. (MIT)
#include "crate.h"
#include "json.h"
#include "sha256.h"
#include "zip.h"

#include <cstring>
#include <map>
#include <set>

namespace rbfiles {
namespace {

constexpr const char *kMime = "application/x-rbicrate";
constexpr const char *kLegacyMime = "application/vnd.rbi.crate";

bool safePath(const std::string &p)
{
    if (p.empty() || p[0] == '/' || p[0] == '\\') return false;
    if (p.size() > 1 && p[1] == ':') return false;               // C:
    if (p.find('\\') != std::string::npos) return false;
    size_t start = 0;
    while (start <= p.size()) {
        size_t end = p.find('/', start);
        if (end == std::string::npos) end = p.size();
        std::string part = p.substr(start, end - start);
        if (part == "..") return false;
        start = end + 1;
    }
    return true;
}

void add(CrateReport &r, CrateIssue::Kind k, std::string path, std::string detail)
{
    r.issues.push_back({k, std::move(path), std::move(detail)});
}

} // namespace

const char *CrateIssue::code(Kind k)
{
    switch (k) {
    case Kind::BadHeader: return "BAD_HEADER";
    case Kind::BadManifest: return "BAD_MANIFEST";
    case Kind::UnsafePath: return "UNSAFE_PATH";
    case Kind::MissingEntry: return "MISSING_ENTRY";
    case Kind::UntrackedEntry: return "UNTRACKED_ENTRY";
    case Kind::HashMismatch: return "HASH_MISMATCH";
    case Kind::SizeMismatch: return "SIZE_MISMATCH";
    case Kind::Unreadable: return "UNREADABLE";
    }
    return "?";
}

bool hasCrateMagic(const uint8_t *data, size_t size)
{
    static const char magic[] = "mimetypeapplication/x-rbicrate";
    const size_t n = sizeof magic - 1;
    return size >= 30 + n && std::memcmp(data, "PK\x03\x04", 4) == 0 && std::memcmp(data + 30, magic, n) == 0;
}

CrateReport verifyCrate(const std::string &path, uint64_t maxUnpacked)
{
    ZipReader zip;
    if (!zip.open(path)) {
        CrateReport r;
        r.error = zip.error();
        return r;
    }
    return verifyCrateBytes(zip.bytes(), maxUnpacked);
}

CrateReport verifyCrateBytes(std::vector<uint8_t> bytes, uint64_t maxUnpacked)
{
    CrateReport r;
    ZipReader zip;
    if (!zip.openBytes(std::move(bytes))) {
        r.error = zip.error();
        return r;
    }
    const ZipEntry *manifestEntry = zip.find("rbi-crate.json");
    if (!manifestEntry) {
        r.error = "there's no rbi-crate.json in it, so it isn't an RBI crate";
        return r;
    }

    // 1. The mimetype entry: first, STORED, no extra field, sizes in the header, exact text.
    std::string mime;
    const ZipEntry *mimeEntry = zip.find("mimetype");
    if (mimeEntry) {
        if (auto data = zip.read(*mimeEntry, 64)) mime.assign(data->begin(), data->end());
    }
    r.legacy = mime != kMime;
    if (!r.legacy) {
        const ZipEntry &first = zip.entries().front();
        auto h = zip.localHeader(first);
        if (first.name != "mimetype") add(r, CrateIssue::Kind::BadHeader, "mimetype", "it isn't the first file in the archive");
        else if (!h || h->method != 0) add(r, CrateIssue::Kind::BadHeader, "mimetype", "it's compressed; it must be stored");
        else if (h->extraLength != 0) add(r, CrateIssue::Kind::BadHeader, "mimetype", "its header has extra bytes");
        else if (h->flags & 8) add(r, CrateIssue::Kind::BadHeader, "mimetype", "its sizes aren't in its header");
        else if (!hasCrateMagic(zip.bytes().data(), zip.bytes().size()))
            add(r, CrateIssue::Kind::BadHeader, "mimetype", "the first bytes aren't the .rbicrate signature");
    } else if (!mime.empty() && mime != kLegacyMime) {
        add(r, CrateIssue::Kind::BadHeader, "mimetype", "it says " + mime);
    }

    // 2. The manifest.
    auto manifestBytes = zip.read(*manifestEntry, 16u << 20);
    if (!manifestBytes) {
        r.error = "couldn't read rbi-crate.json: " + zip.error();
        return r;
    }
    std::string why;
    auto manifest = Json::parse(std::string(manifestBytes->begin(), manifestBytes->end()), &why);
    if (!manifest || !manifest->isObject()) {
        r.isCrate = true;
        add(r, CrateIssue::Kind::BadManifest, "rbi-crate.json", manifest ? "it isn't a JSON object" : "it isn't valid JSON: " + why);
        return r;
    }
    r.isCrate = true;
    const Json &m = *manifest;
    if (!r.legacy && m.get("specVersion") == nullptr && m.getString("format") == "rbi-crate") r.legacy = true;

    std::vector<CrateFile> listed;
    if (!r.legacy) {
        r.specVersion = m.getString("specVersion");
        r.kind = m.getString("kind", "generic");
        r.id = m.getString("id");
        r.name = m.getString("name");
        r.description = m.getString("description");
        r.created = m.getString("created");
        if (const Json *by = m.get("createdBy"); by && by->isObject()) {
            r.author = by->getString("author");
            r.tool = by->getString("tool");
        }
        for (const char *req : {"specVersion", "kind", "id", "name", "created", "entries"})
            if (!m.get(req)) add(r, CrateIssue::Kind::BadManifest, "rbi-crate.json", std::string("it has no ") + req);
        if (!r.specVersion.empty() && r.specVersion != "1.0")
            add(r, CrateIssue::Kind::BadManifest, "rbi-crate.json", "specVersion " + r.specVersion + " is newer than RB-Files knows");
        if (const Json *entries = m.get("entries"); entries && entries->isArray()) {
            for (const Json &e : entries->items()) {
                std::string p = e.getString("path");
                if (p.rfind("files/", 0) != 0) {
                    add(r, CrateIssue::Kind::BadManifest, p, "its path doesn't start with files/");
                    continue;
                }
                const Json *size = e.get("size");
                listed.push_back({p.substr(6), size && size->isNumber() ? uint64_t(size->number()) : 0, e.getString("sha256"), false});
            }
        } else if (m.get("entries")) {
            add(r, CrateIssue::Kind::BadManifest, "rbi-crate.json", "entries isn't a list");
        }
    } else {
        r.specVersion = "earlier";
        r.kind = "generic";
        r.name = m.getString("label");
        r.author = m.getString("packedBy");
        r.created = m.getString("packedAt");
        if (const Json *files = m.get("files"); files && files->isArray()) {
            for (const Json &e : files->items()) {
                const Json *size = e.get("bytes");
                CrateFile f{e.getString("path"), size && size->isNumber() ? uint64_t(size->number()) : UINT64_MAX, e.getString("sha256"), false};
                listed.push_back(f);
            }
        } else {
            add(r, CrateIssue::Kind::BadManifest, "rbi-crate.json", "it has no list of files");
        }
    }
    if (const Json *tags = m.get("tags"); tags && tags->isArray())
        for (const Json &t : tags->items())
            if (t.isString()) r.tags.push_back(t.str());

    // 3-5. Every listed file: safe path, present, right size, right hash. Then what's untracked.
    std::set<std::string> seen;
    uint64_t unpacked = 0;
    for (CrateFile &f : listed) {
        seen.insert(f.path);
        if (!safePath(f.path)) {
            add(r, CrateIssue::Kind::UnsafePath, f.path, "the path could escape the folder it's unpacked into");
            r.files.push_back(f);
            continue;
        }
        const ZipEntry *ze = zip.find("files/" + f.path);
        if (!ze) {
            add(r, CrateIssue::Kind::MissingEntry, f.path, "the manifest lists it but it isn't in the archive");
            r.files.push_back(f);
            continue;
        }
        if (f.size == UINT64_MAX) f.size = ze->size;   // earlier crates sometimes left sizes out
        unpacked += ze->size;
        if (unpacked > maxUnpacked) {
            add(r, CrateIssue::Kind::Unreadable, f.path, "the crate unpacks to more than the size limit");
            r.files.push_back(f);
            break;
        }
        auto data = zip.read(*ze, maxUnpacked);
        if (!data) {
            add(r, CrateIssue::Kind::Unreadable, f.path, zip.error());
        } else if (data->size() != f.size) {
            add(r, CrateIssue::Kind::SizeMismatch, f.path,
                "it's " + std::to_string(data->size()) + " bytes; the manifest says " + std::to_string(f.size));
        } else if (Sha256::hex(data->data(), data->size()) != f.sha256) {
            add(r, CrateIssue::Kind::HashMismatch, f.path, "its SHA-256 isn't the one in the manifest: it was changed");
        } else {
            f.ok = true;
        }
        r.totalSize += f.size;
        r.files.push_back(f);
    }
    for (const ZipEntry &e : zip.entries()) {
        if (e.name.rfind("files/", 0) != 0 || e.isDirectory()) {
            if (e.name != "mimetype" && e.name != "rbi-crate.json" && !e.isDirectory() && e.name.rfind("files/", 0) != 0)
                add(r, CrateIssue::Kind::UntrackedEntry, e.name, "it's outside files/ and not part of the format");
            continue;
        }
        std::string rel = e.name.substr(6);
        if (!safePath(rel)) add(r, CrateIssue::Kind::UnsafePath, rel, "the path could escape the folder it's unpacked into");
        else if (!seen.count(rel)) add(r, CrateIssue::Kind::UntrackedEntry, rel, "it's in the archive but the manifest doesn't list it");
    }
    r.verified = r.issues.empty();
    return r;
}

} // namespace rbfiles
