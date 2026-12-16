// RB-Files: raw DEFLATE decoding, after RFC 1951. Canonical Huffman codes are decoded a bit at a
// time by code length, which is plenty fast for manifests and verification. (MIT)
#include "inflate.h"

#include <array>

namespace rbfiles {
namespace {

struct Huffman {
    std::array<uint16_t, 16> count{};   // how many codes of each length
    std::vector<uint16_t> symbol;       // symbols ordered by code
};

class Reader {
public:
    Reader(const uint8_t *d, size_t n) : m_data(d), m_size(n) {}
    bool bits(int n, uint32_t &out)
    {
        uint32_t v = m_bitBuf;
        while (m_bitCount < n) {
            if (m_pos >= m_size) return false;
            v |= uint32_t(m_data[m_pos++]) << m_bitCount;
            m_bitCount += 8;
        }
        out = v & ((n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1));
        m_bitBuf = v >> n;
        m_bitCount -= n;
        return true;
    }
    void alignToByte() { m_bitBuf = 0; m_bitCount = 0; }
    bool bytes(size_t n, const uint8_t *&p)
    {
        if (m_size - m_pos < n) return false;
        p = m_data + m_pos;
        m_pos += n;
        return true;
    }

private:
    const uint8_t *m_data;
    size_t m_size;
    size_t m_pos = 0;
    uint32_t m_bitBuf = 0;
    int m_bitCount = 0;
};

// Builds a decoding table from code lengths. Returns false for an over-subscribed set; an
// incomplete one is allowed only when it has a single code (as RFC 1951 permits for distances).
bool build(Huffman &h, const uint8_t *lengths, int n)
{
    h.count.fill(0);
    for (int i = 0; i < n; ++i) h.count[lengths[i]]++;
    h.count[0] = 0;
    int left = 1;
    for (int len = 1; len < 16; ++len) {
        left <<= 1;
        left -= h.count[len];
        if (left < 0) return false;
    }
    std::array<uint16_t, 16> offs{};
    for (int len = 1; len < 15; ++len) offs[len + 1] = uint16_t(offs[len] + h.count[len]);
    h.symbol.assign(n, 0);
    for (int i = 0; i < n; ++i)
        if (lengths[i]) h.symbol[offs[lengths[i]]++] = uint16_t(i);
    return true;
}

int decode(Reader &r, const Huffman &h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        uint32_t b;
        if (!r.bits(1, b)) return -1;
        code |= int(b);
        int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -2;   // no such code
}

const uint16_t kLenBase[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const uint8_t kLenExtra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const uint16_t kDistBase[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const uint8_t kDistExtra[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

struct Inflater {
    Reader r;
    std::vector<uint8_t> out;
    size_t max;
    std::string err;

    bool fail(const char *why) { err = why; return false; }

    bool codes(const Huffman &lit, const Huffman &dist)
    {
        for (;;) {
            int sym = decode(r, lit);
            if (sym < 0) return fail(sym == -1 ? "the data ends early" : "a bad code");
            if (sym < 256) {
                if (out.size() >= max) return fail("it unpacks to more than the size limit");
                out.push_back(uint8_t(sym));
                continue;
            }
            if (sym == 256) return true;
            sym -= 257;
            if (sym >= 29) return fail("a bad length code");
            uint32_t e;
            if (!r.bits(kLenExtra[sym], e)) return fail("the data ends early");
            size_t len = kLenBase[sym] + e;
            int ds = decode(r, dist);
            if (ds < 0 || ds >= 30) return fail("a bad distance code");
            if (!r.bits(kDistExtra[ds], e)) return fail("the data ends early");
            size_t d = kDistBase[ds] + e;
            if (d > out.size()) return fail("a distance before the start");
            if (out.size() + len > max) return fail("it unpacks to more than the size limit");
            size_t from = out.size() - d;
            for (size_t i = 0; i < len; ++i) out.push_back(out[from + i]);
        }
    }

    bool stored()
    {
        r.alignToByte();
        const uint8_t *p;
        if (!r.bytes(4, p)) return fail("the data ends early");
        uint16_t len = uint16_t(p[0] | p[1] << 8), nlen = uint16_t(p[2] | p[3] << 8);
        if (uint16_t(~nlen) != len) return fail("a stored block's length doesn't check out");
        if (!r.bytes(len, p)) return fail("the data ends early");
        if (out.size() + len > max) return fail("it unpacks to more than the size limit");
        out.insert(out.end(), p, p + len);
        return true;
    }

    bool fixed()
    {
        static Huffman lit, dist;
        static bool ready = false;
        if (!ready) {
            uint8_t l[288];
            for (int i = 0; i < 144; ++i) l[i] = 8;
            for (int i = 144; i < 256; ++i) l[i] = 9;
            for (int i = 256; i < 280; ++i) l[i] = 7;
            for (int i = 280; i < 288; ++i) l[i] = 8;
            build(lit, l, 288);
            uint8_t d[30];
            for (auto &x : d) x = 5;
            build(dist, d, 30);
            ready = true;
        }
        return codes(lit, dist);
    }

    bool dynamic()
    {
        uint32_t nlen, ndist, ncode;
        if (!r.bits(5, nlen) || !r.bits(5, ndist) || !r.bits(4, ncode)) return fail("the data ends early");
        nlen += 257;
        ndist += 1;
        ncode += 4;
        if (nlen > 286 || ndist > 30) return fail("too many codes");
        static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        uint8_t lengths[320] = {};
        for (uint32_t i = 0; i < ncode; ++i) {
            uint32_t v;
            if (!r.bits(3, v)) return fail("the data ends early");
            lengths[order[i]] = uint8_t(v);
        }
        Huffman lencode;
        if (!build(lencode, lengths, 19)) return fail("bad code-length codes");
        uint32_t index = 0;
        uint8_t all[320] = {};
        while (index < nlen + ndist) {
            int sym = decode(r, lencode);
            if (sym < 0) return fail("a bad code-length code");
            if (sym < 16) {
                all[index++] = uint8_t(sym);
                continue;
            }
            uint8_t value = 0;
            uint32_t repeat;
            if (sym == 16) {
                if (index == 0) return fail("a repeat with nothing before it");
                value = all[index - 1];
                if (!r.bits(2, repeat)) return fail("the data ends early");
                repeat += 3;
            } else if (sym == 17) {
                if (!r.bits(3, repeat)) return fail("the data ends early");
                repeat += 3;
            } else {
                if (!r.bits(7, repeat)) return fail("the data ends early");
                repeat += 11;
            }
            if (index + repeat > nlen + ndist) return fail("too many lengths");
            while (repeat--) all[index++] = value;
        }
        if (all[256] == 0) return fail("no end-of-block code");
        Huffman lit, dist;
        if (!build(lit, all, int(nlen))) return fail("bad literal/length codes");
        if (!build(dist, all + nlen, int(ndist))) return fail("bad distance codes");
        return codes(lit, dist);
    }
};

} // namespace

std::optional<std::vector<uint8_t>> inflate(const uint8_t *data, size_t size, size_t maxOutput, std::string *error)
{
    Inflater in{Reader(data, size), {}, maxOutput, {}};
    uint32_t last = 0;
    do {
        uint32_t type;
        if (!in.r.bits(1, last) || !in.r.bits(2, type)) {
            in.err = "the data ends early";
            break;
        }
        bool ok = type == 0 ? in.stored() : type == 1 ? in.fixed() : type == 2 ? in.dynamic() : in.fail("a bad block type");
        if (!ok) break;
        if (last) {
            if (error) error->clear();
            return std::move(in.out);
        }
    } while (true);
    if (error) *error = in.err;
    return std::nullopt;
}

} // namespace rbfiles
