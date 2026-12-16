// RB-Files: ZIP reading. (MIT)
#include "zip.h"
#include "inflate.h"

#include <fstream>

namespace rbfiles {
namespace {

uint16_t u16(const uint8_t *p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t u32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint64_t u64(const uint8_t *p) { return uint64_t(u32(p)) | uint64_t(u32(p + 4)) << 32; }

} // namespace

uint32_t ZipReader::crc32(const uint8_t *data, size_t size)
{
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

bool ZipReader::open(const std::string &path, uint64_t maxFileSize)
{
    m_entries.clear();
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) {
        m_error = "couldn't open the file";
        return false;
    }
    auto size = static_cast<uint64_t>(f.tellg());
    if (size > maxFileSize) {
        m_error = "the file is too big to look inside";
        return false;
    }
    std::vector<uint8_t> bytes(size);
    f.seekg(0);
    if (size && !f.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(size))) {
        m_error = "couldn't read the file";
        return false;
    }
    return openBytes(std::move(bytes));
}

bool ZipReader::openBytes(std::vector<uint8_t> bytes)
{
    m_bytes = std::move(bytes);
    m_entries.clear();
    m_error.clear();
    return parse();
}

bool ZipReader::parse()
{
    const auto &b = m_bytes;
    if (b.size() < 22) {
        m_error = "it's too short to be a ZIP archive";
        return false;
    }
    // The end-of-central-directory record is in the last 22 + 65535 bytes (after it, a comment).
    size_t eocd = std::string::npos;
    size_t lowest = b.size() > 22 + 65535 ? b.size() - 22 - 65535 : 0;
    for (size_t p = b.size() - 22 + 1; p-- > lowest;) {
        if (u32(&b[p]) == 0x06054b50 && p + 22 + u16(&b[p + 20]) == b.size()) {
            eocd = p;
            break;
        }
    }
    if (eocd == std::string::npos) {
        m_error = "it isn't a ZIP archive (no end of central directory)";
        return false;
    }
    uint64_t count = u16(&b[eocd + 10]);
    uint64_t cdSize = u32(&b[eocd + 12]);
    uint64_t cdOffset = u32(&b[eocd + 16]);
    if (count == 0xFFFF || cdOffset == 0xFFFFFFFFu) {   // ZIP64
        if (eocd < 20 || u32(&b[eocd - 20]) != 0x07064b50) {
            m_error = "a ZIP64 archive without its locator";
            return false;
        }
        uint64_t z = u64(&b[eocd - 20 + 8]);
        if (z + 56 > b.size() || u32(&b[z]) != 0x06064b50) {
            m_error = "a broken ZIP64 record";
            return false;
        }
        count = u64(&b[z + 32]);
        cdSize = u64(&b[z + 40]);
        cdOffset = u64(&b[z + 48]);
    }
    if (cdOffset + cdSize > b.size()) {
        m_error = "the central directory runs past the end of the file";
        return false;
    }
    size_t p = size_t(cdOffset);
    for (uint64_t n = 0; n < count; ++n) {
        if (p + 46 > b.size() || u32(&b[p]) != 0x02014b50) {
            m_error = "a broken central directory";
            return false;
        }
        ZipEntry e;
        e.flags = u16(&b[p + 8]);
        e.method = u16(&b[p + 10]);
        e.crc32 = u32(&b[p + 16]);
        e.compressedSize = u32(&b[p + 20]);
        e.size = u32(&b[p + 24]);
        uint16_t nameLen = u16(&b[p + 28]), extraLen = u16(&b[p + 30]), commentLen = u16(&b[p + 32]);
        e.localHeaderOffset = u32(&b[p + 42]);
        if (p + 46 + nameLen + extraLen + commentLen > b.size()) {
            m_error = "a broken central directory";
            return false;
        }
        e.name.assign(reinterpret_cast<const char *>(&b[p + 46]), nameLen);
        // ZIP64 sizes and offset live in extra field 0x0001, in this order, when the 32-bit ones are full.
        size_t x = p + 46 + nameLen, xend = x + extraLen;
        while (x + 4 <= xend) {
            uint16_t id = u16(&b[x]), len = u16(&b[x + 2]);
            if (x + 4 + len > xend) break;
            if (id == 0x0001) {
                size_t q = x + 4, qend = q + len;
                if (e.size == 0xFFFFFFFFu && q + 8 <= qend) { e.size = u64(&b[q]); q += 8; }
                if (e.compressedSize == 0xFFFFFFFFu && q + 8 <= qend) { e.compressedSize = u64(&b[q]); q += 8; }
                if (e.localHeaderOffset == 0xFFFFFFFFu && q + 8 <= qend) { e.localHeaderOffset = u64(&b[q]); }
            }
            x += 4 + len;
        }
        m_entries.push_back(std::move(e));
        p += 46 + nameLen + extraLen + commentLen;
    }
    return true;
}

const ZipEntry *ZipReader::find(const std::string &name) const
{
    for (const auto &e : m_entries)
        if (e.name == name) return &e;
    return nullptr;
}

std::optional<ZipReader::LocalHeader> ZipReader::localHeader(const ZipEntry &e) const
{
    const auto &b = m_bytes;
    uint64_t p = e.localHeaderOffset;
    if (p + 30 > b.size() || u32(&b[p]) != 0x04034b50) {
        m_error = "a missing local header for " + e.name;
        return std::nullopt;
    }
    LocalHeader h;
    h.flags = u16(&b[p + 6]);
    h.method = u16(&b[p + 8]);
    h.nameLength = u16(&b[p + 26]);
    h.extraLength = u16(&b[p + 28]);
    h.dataOffset = p + 30 + h.nameLength + h.extraLength;
    return h;
}

std::optional<std::vector<uint8_t>> ZipReader::read(const ZipEntry &e, uint64_t maxSize) const
{
    auto h = localHeader(e);
    if (!h) return std::nullopt;
    if (e.flags & 1) {
        m_error = e.name + " is encrypted";
        return std::nullopt;
    }
    if (e.size > maxSize) {
        m_error = e.name + " is bigger than the size limit";
        return std::nullopt;
    }
    if (h->dataOffset + e.compressedSize > m_bytes.size()) {
        m_error = e.name + " runs past the end of the file";
        return std::nullopt;
    }
    const uint8_t *data = m_bytes.data() + h->dataOffset;
    std::vector<uint8_t> out;
    if (e.method == 0) {
        if (e.compressedSize != e.size) {
            m_error = e.name + " is stored with two different sizes";
            return std::nullopt;
        }
        out.assign(data, data + e.size);
    } else if (e.method == 8) {
        std::string why;
        auto r = inflate(data, size_t(e.compressedSize), size_t(maxSize), &why);
        if (!r) {
            m_error = e.name + ": " + why;
            return std::nullopt;
        }
        out = std::move(*r);
    } else {
        m_error = e.name + " uses compression method " + std::to_string(e.method) + ", which RB-Files can't read";
        return std::nullopt;
    }
    if (out.size() != e.size) {
        m_error = e.name + " unpacks to a different size than the archive says";
        return std::nullopt;
    }
    if (crc32(out.data(), out.size()) != e.crc32) {
        m_error = e.name + " fails its CRC-32 check";
        return std::nullopt;
    }
    return out;
}

} // namespace rbfiles
