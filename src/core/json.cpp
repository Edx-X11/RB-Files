// RB-Files: a small, strict JSON reader (RFC 8259). (MIT)
#include "json.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>

namespace rbfiles {

class JsonParser {
public:
    explicit JsonParser(const std::string &t) : s(t) {}

    bool parseDocument(Json &out)
    {
        ws();
        if (!value(out, 0)) return false;
        ws();
        if (i != s.size()) return fail("text after the end");
        return true;
    }
    std::string error;

private:
    const std::string &s;
    size_t i = 0;

    bool fail(const std::string &why)
    {
        if (error.empty()) error = why + " at character " + std::to_string(i + 1);
        return false;
    }
    void ws()
    {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }
    bool literal(const char *word)
    {
        size_t n = std::char_traits<char>::length(word);
        if (s.compare(i, n, word) != 0) return fail("an unknown word");
        i += n;
        return true;
    }
    static void utf8(std::string &out, uint32_t c)
    {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 0x3F)); out += char(0x80 | (c & 0x3F)); }
        else { out += char(0xF0 | c >> 18); out += char(0x80 | (c >> 12 & 0x3F)); out += char(0x80 | (c >> 6 & 0x3F)); out += char(0x80 | (c & 0x3F)); }
    }
    bool hex4(uint32_t &v)
    {
        if (i + 4 > s.size()) return fail("a short \\u escape");
        v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= uint32_t(c - '0');
            else if (c >= 'a' && c <= 'f') v |= uint32_t(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= uint32_t(c - 'A' + 10);
            else return fail("a bad \\u escape");
        }
        return true;
    }
    bool string(std::string &out)
    {
        ++i;   // the opening quote
        while (true) {
            if (i >= s.size()) return fail("a string that never ends");
            unsigned char c = static_cast<unsigned char>(s[i++]);
            if (c == '"') return true;
            if (c < 0x20) return fail("a control character in a string");
            if (c != '\\') {
                out += char(c);
                continue;
            }
            if (i >= s.size()) return fail("a string that never ends");
            char e = s[i++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                uint32_t v = 0;
                if (!hex4(v)) return false;
                if (v >= 0xD800 && v < 0xDC00) {   // a surrogate pair
                    uint32_t lo = 0;
                    if (s.compare(i, 2, "\\u") != 0) return fail("half a surrogate pair");
                    i += 2;
                    if (!hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return fail("half a surrogate pair");
                    v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
                }
                utf8(out, v);
                break;
            }
            default: return fail("an unknown escape");
            }
        }
    }
    bool number(Json &out)
    {
        size_t start = i;
        if (s[i] == '-') ++i;
        if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) return fail("a bad number");
        if (s[i] == '0') ++i;
        else while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        if (i < s.size() && s[i] == '.') {
            ++i;
            if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) return fail("a bad number");
            while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) return fail("a bad number");
            while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        out.m_type = Json::Type::Number;
        out.m_number = std::strtod(s.substr(start, i - start).c_str(), nullptr);
        return true;
    }
    bool value(Json &out, int depth)
    {
        if (depth > 64) return fail("nesting too deep");
        if (i >= s.size()) return fail("the text ends early");
        char c = s[i];
        if (c == '{') {
            out.m_type = Json::Type::Object;
            ++i;
            ws();
            if (i < s.size() && s[i] == '}') { ++i; return true; }
            while (true) {
                ws();
                if (i >= s.size() || s[i] != '"') return fail("a member without a quoted name");
                std::string key;
                if (!string(key)) return false;
                ws();
                if (i >= s.size() || s[i] != ':') return fail("a missing ':'");
                ++i;
                ws();
                Json v;
                if (!value(v, depth + 1)) return false;
                out.m_members.emplace_back(std::move(key), std::move(v));
                ws();
                if (i < s.size() && s[i] == ',') { ++i; continue; }
                if (i < s.size() && s[i] == '}') { ++i; return true; }
                return fail("a missing ',' or '}'");
            }
        }
        if (c == '[') {
            out.m_type = Json::Type::Array;
            ++i;
            ws();
            if (i < s.size() && s[i] == ']') { ++i; return true; }
            while (true) {
                ws();
                Json v;
                if (!value(v, depth + 1)) return false;
                out.m_items.push_back(std::move(v));
                ws();
                if (i < s.size() && s[i] == ',') { ++i; continue; }
                if (i < s.size() && s[i] == ']') { ++i; return true; }
                return fail("a missing ',' or ']'");
            }
        }
        if (c == '"') {
            out.m_type = Json::Type::String;
            return string(out.m_string);
        }
        if (c == 't') { out.m_type = Json::Type::Bool; out.m_bool = true; return literal("true"); }
        if (c == 'f') { out.m_type = Json::Type::Bool; return literal("false"); }
        if (c == 'n') return literal("null");
        if (c == '-' || isdigit(static_cast<unsigned char>(c))) return number(out);
        return fail("an unexpected character");
    }
};

std::optional<Json> Json::parse(const std::string &text, std::string *error)
{
    JsonParser p(text);
    Json out;
    if (!p.parseDocument(out)) {
        if (error) *error = p.error;
        return std::nullopt;
    }
    return out;
}

const Json *Json::get(const std::string &key) const
{
    for (const auto &[k, v] : m_members)
        if (k == key) return &v;
    return nullptr;
}

std::string Json::getString(const std::string &key, const std::string &fallback) const
{
    const Json *v = get(key);
    return v && v->isString() ? v->str() : fallback;
}

} // namespace rbfiles
