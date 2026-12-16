// RB-Files: reads ZIP archives (PKWARE APPNOTE): the central directory, then STORED and DEFLATE
// entries. Enough for .rbicrate files and looking inside ordinary zips. (MIT)
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rbfiles {

struct ZipEntry {
    std::string name;           // as stored: forward slashes, UTF-8 (or CP437 for old tools)
    uint16_t method = 0;        // 0 stored, 8 deflate
    uint32_t crc32 = 0;
    uint64_t compressedSize = 0;
    uint64_t size = 0;
    uint64_t localHeaderOffset = 0;
    uint16_t flags = 0;
    bool isDirectory() const { return !name.empty() && name.back() == '/'; }
};

class ZipReader {
public:
    // Reads the whole file into memory; archives bigger than maxFileSize are refused.
    bool open(const std::string &path, uint64_t maxFileSize = 1ull << 31);
    bool openBytes(std::vector<uint8_t> bytes);

    const std::vector<ZipEntry> &entries() const { return m_entries; }
    const ZipEntry *find(const std::string &name) const;
    std::optional<std::vector<uint8_t>> read(const ZipEntry &e, uint64_t maxSize = 1ull << 30) const;

    // The local header of entry 0: its extra-field length and whether its sizes are in the
    // header (no data descriptor). The .rbicrate spec checks these for the mimetype entry.
    struct LocalHeader { uint16_t method = 0; uint16_t flags = 0; uint16_t nameLength = 0; uint16_t extraLength = 0; uint64_t dataOffset = 0; };
    std::optional<LocalHeader> localHeader(const ZipEntry &e) const;

    const std::vector<uint8_t> &bytes() const { return m_bytes; }
    const std::string &error() const { return m_error; }

    static uint32_t crc32(const uint8_t *data, size_t size);

private:
    bool parse();
    std::vector<uint8_t> m_bytes;
    std::vector<ZipEntry> m_entries;
    mutable std::string m_error;
};

} // namespace rbfiles
