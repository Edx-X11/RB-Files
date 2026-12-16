// RB-Files: a small JSON reader, enough for .rbicrate manifests. (MIT)
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace rbfiles {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    static std::optional<Json> parse(const std::string &text, std::string *error = nullptr);

    Type type() const { return m_type; }
    bool isObject() const { return m_type == Type::Object; }
    bool isArray() const { return m_type == Type::Array; }
    bool isString() const { return m_type == Type::String; }
    bool isNumber() const { return m_type == Type::Number; }

    const std::string &str() const { return m_string; }
    double number() const { return m_number; }
    bool boolean() const { return m_bool; }
    const std::vector<Json> &items() const { return m_items; }
    const std::vector<std::pair<std::string, Json>> &members() const { return m_members; }

    // The member called key, or nullptr. Objects keep their members in order.
    const Json *get(const std::string &key) const;
    std::string getString(const std::string &key, const std::string &fallback = {}) const;

private:
    friend class JsonParser;
    Type m_type = Type::Null;
    bool m_bool = false;
    double m_number = 0;
    std::string m_string;
    std::vector<Json> m_items;
    std::vector<std::pair<std::string, Json>> m_members;
};

} // namespace rbfiles
