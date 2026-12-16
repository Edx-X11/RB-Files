// RB-Files: SHA-256 (FIPS 180-4), streamed. (MIT)
#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace rbfiles {

class Sha256 {
public:
    Sha256();
    void update(const void *data, size_t size);
    std::array<uint8_t, 32> finish();
    std::string finishHex();   // lowercase, as .rbicrate manifests write it
    static std::string hex(const void *data, size_t size);

private:
    void block(const uint8_t *p);
    uint32_t m_h[8];
    uint8_t m_buf[64];
    size_t m_bufLen = 0;
    uint64_t m_total = 0;
};

} // namespace rbfiles
