// RB-Files core tests: inflate, SHA-256, ZIP, JSON, .rbicrate verification and the file helpers.
// No Qt, so they run anywhere: ctest, or ./core_tests. (MIT)
#include "crate.h"
#include "files.h"
#include "inflate.h"
#include "json.h"
#include "sha256.h"
#include "unpack.h"
#include "update.h"
#include "zip.h"

#include <filesystem>

#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace rbfiles;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++g_failed;                                                                   \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                 \
        }                                                                                 \
    } while (0)
#define CHECK_EQ(a, b)                                                                    \
    do {                                                                                  \
        ++g_checks;                                                                       \
        auto va = (a);                                                                    \
        auto vb = (b);                                                                    \
        if (!(va == vb)) {                                                                \
            ++g_failed;                                                                   \
            std::ostringstream o;                                                         \
            o << va << " != " << vb;                                                      \
            std::printf("  FAIL %s:%d: %s == %s (%s)\n", __FILE__, __LINE__, #a, #b, o.str().c_str()); \
        }                                                                                 \
    } while (0)

static std::string data(const std::string &name) { return std::string(RBFILES_TEST_DATA) + "/" + name; }

static std::string slurp(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}

static void sha256Vectors()
{
    std::puts("SHA-256 test vectors");
    CHECK_EQ(Sha256::hex("", 0), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK_EQ(Sha256::hex("abc", 3), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    std::string two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK_EQ(Sha256::hex(two.data(), two.size()), std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    // a million a's, fed in odd-sized pieces
    Sha256 h;
    std::string chunk(997, 'a');
    size_t left = 1000000;
    while (left) {
        size_t n = std::min(left, chunk.size());
        h.update(chunk.data(), n);
        left -= n;
    }
    CHECK_EQ(h.finishHex(), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
}

static void inflateFixed()
{
    std::puts("DEFLATE: a fixed-Huffman stream");
    std::string raw = slurp(data("fixed.deflate"));
    auto out = inflate(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(), 1000);
    CHECK(out.has_value());
    if (out) CHECK_EQ(std::string(out->begin(), out->end()), std::string("abcabcabcabc hello hello"));
    std::string why;
    auto small = inflate(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(), 5, &why);
    CHECK(!small.has_value());
    CHECK(why.find("size limit") != std::string::npos);
    auto cut = inflate(reinterpret_cast<const uint8_t *>(raw.data()), raw.size() / 2, 1000, &why);
    CHECK(!cut.has_value());
    // a stored block, written by hand: final, type 0, length 5
    const uint8_t stored[] = {0x01, 0x05, 0x00, 0xFA, 0xFF, 'h', 'e', 'l', 'l', 'o'};
    auto s = inflate(stored, sizeof stored, 100);
    CHECK(s && std::string(s->begin(), s->end()) == "hello");
    const uint8_t badLen[] = {0x01, 0x05, 0x00, 0x00, 0x00, 'h', 'e', 'l', 'l', 'o'};
    CHECK(!inflate(badLen, sizeof badLen, 100).has_value());
    const uint8_t badType[] = {0x07};
    CHECK(!inflate(badType, sizeof badType, 100).has_value());
}

static void zipReading()
{
    std::puts("ZIP: stored, deflated at levels 1, 6 and 9, a folder, a comment");
    auto expected = Json::parse(slurp(data("expected.json")));
    CHECK(expected.has_value());
    ZipReader z;
    CHECK(z.open(data("zips.zip")));
    CHECK_EQ(z.entries().size(), size_t(9));
    for (const char *n : {"stored.txt", "text-1.txt", "text-6.txt", "text-9.txt"}) {
        const ZipEntry *e = z.find(n);
        CHECK(e != nullptr);
        if (!e) continue;
        auto bytes = z.read(*e);
        CHECK(bytes.has_value());
        if (bytes) CHECK_EQ(Sha256::hex(bytes->data(), bytes->size()), expected->getString("text_sha256"));
    }
    for (auto [n, key] : {std::pair{"words.txt", "words_sha256"}, std::pair{"noise.bin", "noise_sha256"}}) {
        auto bytes = z.read(*z.find(n));
        CHECK(bytes.has_value());
        if (bytes) CHECK_EQ(Sha256::hex(bytes->data(), bytes->size()), expected->getString(key));
    }
    auto empty = z.read(*z.find("empty.txt"));
    CHECK(empty && empty->empty());
    CHECK(z.find("folder/")->isDirectory());
    auto small = z.read(*z.find("folder/small.txt"));
    CHECK(small && std::string(small->begin(), small->end()) == "hi");
    CHECK(!z.read(*z.find("words.txt"), 100).has_value());   // the size limit
    CHECK(z.find("nope") == nullptr);

    // a flipped byte in the deflated data is caught (by a decoding error or the CRC)
    std::vector<uint8_t> bytes = z.bytes();
    auto h = z.localHeader(*z.find("text-9.txt"));
    bytes[h->dataOffset + 10] ^= 0x55;
    ZipReader broken;
    CHECK(broken.openBytes(bytes));
    CHECK(!broken.read(*broken.find("text-9.txt")).has_value());

    ZipReader notZip;
    CHECK(!notZip.openBytes(std::vector<uint8_t>(100, 'x')));
    CHECK(!notZip.error().empty());
    CHECK(!notZip.openBytes({}));
    CHECK_EQ(ZipReader::crc32(reinterpret_cast<const uint8_t *>("123456789"), 9), 0xCBF43926u);
}

static void jsonParsing()
{
    std::puts("JSON");
    auto j = Json::parse(R"({"a": 1.5, "b": [true, false, null], "c": "x\"\u00e9\ud83d\udc11", "d": {"e": -2e3}})");
    CHECK(j.has_value());
    CHECK(j->get("a")->number() == 1.5);
    CHECK_EQ(j->get("b")->items().size(), size_t(3));
    CHECK(j->get("b")->items()[0].boolean());
    CHECK_EQ(j->getString("c"), std::string("x\"\xc3\xa9\xf0\x9f\x90\x91"));
    CHECK(j->get("d")->get("e")->number() == -2000);
    CHECK(j->get("zzz") == nullptr);
    std::string why;
    for (const char *bad : {"", "{", "[1,]", "{\"a\" 1}", "01", "\"\\x\"", "tru", "[1] 2", "\"a\nb\""}) {
        CHECK(!Json::parse(bad, &why).has_value());
    }
    CHECK(!why.empty());
}

static bool hasIssue(const CrateReport &r, CrateIssue::Kind k, const std::string &path)
{
    for (const auto &i : r.issues)
        if (i.kind == k && i.path == path) return true;
    return false;
}

static void crates()
{
    std::puts(".rbicrate: the good sample verifies");
    auto good = verifyCrate(data("harborlight.rbicrate"));
    CHECK(good.isCrate);
    CHECK(!good.legacy);
    CHECK(good.verified);
    CHECK(good.issues.empty());
    CHECK_EQ(good.name, std::string("Harborlight build notes"));
    CHECK_EQ(good.kind, std::string("quill-doc"));
    CHECK_EQ(good.specVersion, std::string("1.0"));
    CHECK_EQ(good.author, std::string("Maddie/Matta (E_DX)"));
    CHECK_EQ(good.files.size(), size_t(3));
    CHECK_EQ(good.tags.size(), size_t(3));
    for (const auto &f : good.files) CHECK(f.ok);
    std::string raw = slurp(data("harborlight.rbicrate"));
    CHECK(hasCrateMagic(reinterpret_cast<const uint8_t *>(raw.data()), raw.size()));
    CHECK(!hasCrateMagic(reinterpret_cast<const uint8_t *>(raw.data()), 40));

    std::puts(".rbicrate: the tampered sample is caught");
    auto bad = verifyCrate(data("harborlight-tampered.rbicrate"));
    CHECK(bad.isCrate);
    CHECK(!bad.verified);
    CHECK(hasIssue(bad, CrateIssue::Kind::UntrackedEntry, "media/extra.sh"));
    bool changed = false;
    for (const auto &i : bad.issues) changed |= i.kind == CrateIssue::Kind::HashMismatch || i.kind == CrateIssue::Kind::SizeMismatch;
    CHECK(changed);
    for (const auto &i : bad.issues) std::printf("    %s %s: %s\n", CrateIssue::code(i.kind), i.path.c_str(), i.detail.c_str());

    std::puts(".rbicrate: an earlier rbi crate");
    auto old = verifyCrate(data("legacy.rbicrate"));
    CHECK(old.isCrate);
    CHECK(old.legacy);
    CHECK(old.verified);
    CHECK_EQ(old.name, std::string("Old crate"));
    CHECK_EQ(old.files.size(), size_t(2));

    std::puts(".rbicrate: paths that climb out are refused");
    auto unsafe = verifyCrate(data("unsafe.rbicrate"));
    CHECK(!unsafe.verified);
    CHECK(hasIssue(unsafe, CrateIssue::Kind::UnsafePath, "../escape.txt"));

    std::puts(".rbicrate: a plain zip isn't a crate; a missing file isn't one either");
    auto plain = verifyCrate(data("zips.zip"));
    CHECK(!plain.isCrate);
    CHECK(!plain.error.empty());
    auto missing = verifyCrate(data("no-such-file.rbicrate"));
    CHECK(!missing.isCrate);

    std::puts(".rbicrate: a file deleted from the archive is MISSING_ENTRY");
    ZipReader z;
    CHECK(z.open(data("legacy.rbicrate")));
    // rename the payload in place: same length, different name
    std::vector<uint8_t> bytes = z.bytes();
    std::string from = "files/readme.txt", to = "files/readmX.txt";
    for (size_t p = 0; p + from.size() <= bytes.size(); ++p)
        if (std::equal(from.begin(), from.end(), bytes.begin() + long(p))) std::copy(to.begin(), to.end(), bytes.begin() + long(p));
    auto gone = verifyCrateBytes(bytes);
    CHECK(hasIssue(gone, CrateIssue::Kind::MissingEntry, "readme.txt"));
    CHECK(hasIssue(gone, CrateIssue::Kind::UntrackedEntry, "readmX.txt"));
}

static std::string tempDir(const char *name)
{
    auto d = std::filesystem::temp_directory_path() / (std::string("rbfiles-test-") + name);
    std::filesystem::remove_all(d);
    std::filesystem::create_directories(d);
    return d.string();
}

static void unpacking()
{
    std::puts("Unpacking: a zip, a crate, a changed crate, an unsafe crate");
    CHECK(safeRelativePath("a/b.txt"));
    CHECK(!safeRelativePath("../a"));
    CHECK(!safeRelativePath("a/../../b"));
    CHECK(!safeRelativePath("/etc/passwd"));
    CHECK(!safeRelativePath("C:/x"));
    CHECK(!safeRelativePath("a\\b"));

    const std::string zdir = tempDir("zip");
    auto z = unpackZip(data("zips.zip"), zdir);
    CHECK(z.ok);
    CHECK_EQ(z.written.size(), size_t(8));
    CHECK_EQ(slurp(zdir + "/folder/small.txt"), std::string("hi"));
    CHECK(std::filesystem::is_directory(zdir + "/folder"));
    // again into the same folder: everything's there already, so nothing is touched
    auto again = unpackZip(data("zips.zip"), zdir);
    CHECK(!again.ok);
    CHECK(again.error.find("already there") != std::string::npos);
    // stopping part way removes what was written
    const std::string sdir = tempDir("stop");
    int calls = 0;
    auto stopped = unpackZip(data("zips.zip"), sdir, [&](uint64_t, uint64_t) { return ++calls < 3; });
    CHECK(!stopped.ok);
    CHECK(std::filesystem::is_empty(sdir) || !std::filesystem::exists(sdir + "/stored.txt"));

    const std::string cdir = tempDir("crate");
    auto c = unpackCrate(data("harborlight.rbicrate"), cdir);
    CHECK(c.ok);
    CHECK_EQ(c.written.size(), size_t(3));
    CHECK(std::filesystem::exists(cdir + "/media/banner.png"));
    CHECK(!std::filesystem::exists(cdir + "/rbi-crate.json"));

    const std::string tdir = tempDir("tampered");
    auto t = unpackCrate(data("harborlight-tampered.rbicrate"), tdir);
    CHECK(!t.ok);
    CHECK(std::filesystem::is_empty(tdir));
    auto forced = unpackCrate(data("harborlight-tampered.rbicrate"), tdir, true);
    CHECK(forced.ok);

    const std::string udir = tempDir("unsafe");
    auto u = unpackCrate(data("unsafe.rbicrate"), udir, true);
    CHECK(!u.ok);
    CHECK(std::filesystem::is_empty(udir));
    for (const auto &d : {zdir, sdir, cdir, tdir, udir}) std::filesystem::remove_all(d);
}

static void helpers()
{
    std::puts("File helpers");
    CHECK_EQ(humanSize(0), std::string("0 bytes"));
    CHECK_EQ(humanSize(1), std::string("1 byte"));
    CHECK_EQ(humanSize(999), std::string("999 bytes"));
    CHECK_EQ(humanSize(1000), std::string("1 KB"));
    CHECK_EQ(humanSize(1500), std::string("1.5 KB"));
    CHECK_EQ(humanSize(12'345'678), std::string("12 MB"));
    CHECK_EQ(humanSize(3'200'000'000ull), std::string("3.2 GB"));
    CHECK_EQ(rbiKind("Install.RBIS"), std::string("RBIScript script"));
    CHECK_EQ(rbiKind("notes.rbicrate"), std::string("RBI crate"));
    CHECK_EQ(rbiKind("Doc.quill.json"), std::string("EDX Quill document"));
    CHECK_EQ(rbiKind("photo.jpg"), std::string());
    CHECK_EQ(rbiIconName("a.rbis"), std::string("text-x-rbiscript"));
    CHECK_EQ(rbiIconName("a.rbicrate"), std::string("application-x-rbicrate"));

    std::set<std::string> taken = {"notes (copy).txt"};
    auto exists = [&](const std::string &n) { return taken.count(n) > 0; };
    CHECK_EQ(copyName("notes.txt", exists), std::string("notes (copy 2).txt"));
    CHECK_EQ(copyName("photos", exists), std::string("photos (copy)"));
    CHECK_EQ(copyName(".bashrc", exists), std::string(".bashrc (copy)"));
    CHECK_EQ(copyName("backup.tar.gz", exists), std::string("backup (copy).tar.gz"));
    CHECK_EQ(copyName("rb-term-0.1-1-x86_64.pkg.tar.zst", exists), std::string("rb-term-0.1-1-x86_64 (copy).pkg.tar.zst"));
    CHECK_EQ(copyName("Notes.quill.json", exists), std::string("Notes (copy).quill.json"));

    std::string why;
    CHECK(badFileName("", &why));
    CHECK(badFileName(".."));
    CHECK(badFileName("a/b"));
    CHECK(badFileName("what?"));
    CHECK(badFileName("trailing."));
    CHECK(!badFileName("Harborlight notes (final).txt"));
    CHECK(!badFileName("£5 caf\xc3\xa9"));
}

static void updates()
{
    CHECK_EQ(versionNumbers("v0.1.17").size(), size_t(3));
    CHECK_EQ(versionNumbers("0.1-ci").size(), size_t(2));
    CHECK(versionNumbers("dev").empty());
    CHECK_EQ(compareVersions("0.1.18", "0.1.17"), 1);
    CHECK_EQ(compareVersions("v0.1.9", "0.1.10"), -1);   // numbers, not letters: 9 < 10
    CHECK_EQ(compareVersions("0.2", "0.1.99"), 1);
    CHECK_EQ(compareVersions("0.1", "0.1.0"), 0);
    CHECK_EQ(compareVersions("0.1.13", "0.1-ci"), 1);      // a CI build counts as 0.1
    CHECK_EQ(updateAsset(InstallKind::WindowsInstaller, "v0.1.20"), std::string("rb-files-0.1.20-windows-x64-setup.exe"));
    CHECK_EQ(updateAsset(InstallKind::MacApp, "0.1.20"), std::string("rb-files-0.1.20-macos.dmg"));
    CHECK(updateAsset(InstallKind::PackageManager, "0.1.20").empty());
    CHECK(updateAsset(InstallKind::Source, "0.1.20").empty());
    const std::string sums =
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855  PKGBUILD\r\n"
        "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD *rb-files-0.1.20-windows-x64-setup.exe\n"
        "not-a-hash  rb-files-0.1.20-macos.dmg\n"
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1  rb-files-0.1.20-macos.dmg.extra\n";
    CHECK_EQ(checksumFor(sums, "rb-files-0.1.20-windows-x64-setup.exe"),
             std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK_EQ(checksumFor(sums, "PKGBUILD"), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK(checksumFor(sums, "rb-files-0.1.20-macos.dmg").empty());   // a broken line, and a name that only starts the same
    CHECK(checksumFor(sums, "missing").empty());
}

int main()
{
    sha256Vectors();
    inflateFixed();
    zipReading();
    jsonParsing();
    crates();
    unpacking();
    helpers();
    updates();
    std::printf("%d checks passed, %d failed\n", g_checks - g_failed, g_failed);
    return g_failed ? 1 : 0;
}
