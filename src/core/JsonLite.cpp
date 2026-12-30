#include "core/JsonLite.h"
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace ftg::core {

namespace {

class Parser {
public:
    explicit Parser(std::string_view src) : m_src(src) {}

    bool Parse(JsonValue& out) {
        SkipWs();
        if (!ParseValue(out)) return false;
        SkipWs();
        return m_pos == m_src.size();
    }

private:
    std::string_view m_src;
    size_t m_pos = 0;

    void SkipWs() noexcept {
        while (m_pos < m_src.size()) {
            const char c = m_src[m_pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++m_pos;
            } else {
                break;
            }
        }
    }

    bool Match(char c) noexcept {
        if (m_pos < m_src.size() && m_src[m_pos] == c) {
            ++m_pos;
            return true;
        }
        return false;
    }

    bool ParseValue(JsonValue& out) {
        SkipWs();
        if (m_pos >= m_src.size()) return false;
        const char c = m_src[m_pos];
        if (c == '{') return ParseObject(out);
        if (c == '"') {
            std::string s;
            if (!ParseString(s)) return false;
            out.data = std::move(s);
            return true;
        }
        if (c == 't' && m_src.substr(m_pos, 4) == "true") {
            m_pos += 4;
            out.data = true;
            return true;
        }
        if (c == 'f' && m_src.substr(m_pos, 5) == "false") {
            m_pos += 5;
            out.data = false;
            return true;
        }
        if (c == 'n' && m_src.substr(m_pos, 4) == "null") {
            m_pos += 4;
            out.data = nullptr;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return ParseNumber(out);
        }
        return false;
    }

    bool ParseObject(JsonValue& out) {
        if (!Match('{')) return false;
        JsonValue::Object obj;
        SkipWs();
        if (Match('}')) {
            out.data = std::move(obj);
            return true;
        }
        while (true) {
            SkipWs();
            std::string key;
            if (!ParseString(key)) return false;
            SkipWs();
            if (!Match(':')) return false;
            JsonValue val;
            if (!ParseValue(val)) return false;
            obj.insert_or_assign(std::move(key), std::move(val));
            SkipWs();
            if (Match('}')) break;
            if (!Match(',')) return false;
        }
        out.data = std::move(obj);
        return true;
    }

    static void AppendUtf8CodePoint(std::string& dst, uint32_t cp) {
        if (cp <= 0x7F) {
            dst.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            dst.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            dst.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            dst.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool ParseHex4(uint32_t& outHex) noexcept {
        if (m_pos + 4 > m_src.size()) return false;
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = m_src[m_pos++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t>(c - 'A' + 10);
            else return false;
        }
        outHex = val;
        return true;
    }

    bool ParseString(std::string& out) {
        if (!Match('"')) return false;
        out.clear();
        while (m_pos < m_src.size()) {
            const char c = m_src[m_pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (m_pos >= m_src.size()) return false;
                const char esc = m_src[m_pos++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!ParseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF && m_pos + 2 <= m_src.size() &&
                            m_src[m_pos] == '\\' && m_src[m_pos + 1] == 'u') {
                            m_pos += 2;
                            uint32_t low = 0;
                            if (!ParseHex4(low)) return false;
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                        AppendUtf8CodePoint(out, cp);
                        break;
                    }
                    default: return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseNumber(JsonValue& out) {
        const size_t start = m_pos;
        bool isFloat = false;
        if (m_src[m_pos] == '-') ++m_pos;
        if (m_pos >= m_src.size() || !std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) {
            return false;
        }
        while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) {
            ++m_pos;
        }
        if (m_pos < m_src.size() && m_src[m_pos] == '.') {
            isFloat = true;
            ++m_pos;
            if (m_pos >= m_src.size() || !std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) {
                return false;
            }
            while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) ++m_pos;
        }
        if (m_pos < m_src.size() && (m_src[m_pos] == 'e' || m_src[m_pos] == 'E')) {
            isFloat = true;
            ++m_pos;
            if (m_pos < m_src.size() && (m_src[m_pos] == '+' || m_src[m_pos] == '-')) ++m_pos;
            if (m_pos >= m_src.size() || !std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) {
                return false;
            }
            while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) ++m_pos;
        }
        const std::string_view token = m_src.substr(start, m_pos - start);
        if (isFloat) {
            double val = 0.0;
            const auto res = std::from_chars(token.data(), token.data() + token.size(), val);
            if (res.ec != std::errc{}) return false;
            out.data = val;
        } else {
            int64_t val = 0;
            const auto res = std::from_chars(token.data(), token.data() + token.size(), val);
            if (res.ec != std::errc{}) return false;
            out.data = val;
        }
        return true;
    }
};

std::string EscapeJsonString(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 4);
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

} // namespace

bool JsonValue::HasKey(std::string_view key) const noexcept {
    const auto* obj = AsObject();
    return obj && obj->find(key) != obj->end();
}

bool JsonValue::GetBool(std::string_view key, bool fallback) const noexcept {
    const auto* obj = AsObject();
    if (!obj) return fallback;
    const auto it = obj->find(key);
    if (it == obj->end()) return fallback;
    if (const auto* b = std::get_if<bool>(&it->second.data)) return *b;
    return fallback;
}

int JsonValue::GetInt(std::string_view key, int fallback) const noexcept {
    const auto* obj = AsObject();
    if (!obj) return fallback;
    const auto it = obj->find(key);
    if (it == obj->end()) return fallback;
    if (const auto* n = std::get_if<int64_t>(&it->second.data)) return static_cast<int>(*n);
    if (const auto* d = std::get_if<double>(&it->second.data)) return static_cast<int>(*d);
    return fallback;
}

double JsonValue::GetDouble(std::string_view key, double fallback) const noexcept {
    const auto* obj = AsObject();
    if (!obj) return fallback;
    const auto it = obj->find(key);
    if (it == obj->end()) return fallback;
    if (const auto* d = std::get_if<double>(&it->second.data)) return *d;
    if (const auto* n = std::get_if<int64_t>(&it->second.data)) return static_cast<double>(*n);
    return fallback;
}

std::string JsonValue::GetString(std::string_view key, std::string_view fallback) const {
    const auto* obj = AsObject();
    if (!obj) return std::string(fallback);
    const auto it = obj->find(key);
    if (it == obj->end()) return std::string(fallback);
    if (const auto* s = std::get_if<std::string>(&it->second.data)) return *s;
    return std::string(fallback);
}

bool ParseJson(std::string_view text, JsonValue& outRoot) {
    // Strip UTF-8 BOM if present
    if (text.size() >= 3 &&
        static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.remove_prefix(3);
    }
    Parser parser(text);
    return parser.Parse(outRoot);
}

std::string SerializeJsonObject(const JsonValue::Object& obj) {
    std::ostringstream oss;
    oss << "{\n";
    size_t idx = 0;
    for (const auto& [k, v] : obj) {
        oss << "  " << EscapeJsonString(k) << ": ";
        if (const auto* b = std::get_if<bool>(&v.data)) {
            oss << (*b ? "true" : "false");
        } else if (const auto* n = std::get_if<int64_t>(&v.data)) {
            oss << *n;
        } else if (const auto* d = std::get_if<double>(&v.data)) {
            char buf[64]{};
            const auto res = std::to_chars(buf, buf + sizeof(buf), *d, std::chars_format::general, 4);
            std::string num(buf, static_cast<size_t>(res.ptr - buf));
            if (num.find('.') == std::string::npos && num.find('e') == std::string::npos) {
                num += ".0";
            }
            oss << num;
        } else if (const auto* s = std::get_if<std::string>(&v.data)) {
            oss << EscapeJsonString(*s);
        } else {
            oss << "null";
        }
        if (++idx < obj.size()) {
            oss << ",";
        }
        oss << "\n";
    }
    oss << "}\n";
    return oss.str();
}

} // namespace ftg::core
