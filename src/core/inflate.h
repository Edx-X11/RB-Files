// RB-Files: raw DEFLATE (RFC 1951) decoding, for reading ZIP entries without zlib. (MIT)
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rbfiles {

// Decodes a raw DEFLATE stream. Stops with an error past maxOutput bytes, so a small archive
// can't unpack into an enormous one. On failure returns nothing and says why in *error.
std::optional<std::vector<uint8_t>> inflate(const uint8_t *data, size_t size, size_t maxOutput, std::string *error = nullptr);

} // namespace rbfiles
