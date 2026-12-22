#pragma once

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

// Zero-dependency header-only UTF-8 JSON parser (no exceptions).
struct JsonValue {
    enum class Type {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object
    };

    Type type = Type::Null;
    bool boolVal = false;
    double numVal = 0.0;
    std::string strVal;
    std::vector<JsonValue> arrVal;
    std::vector<std::pair<std::string, JsonValue>> objVal;

    bool IsNull() const   { return type == Type::Null; }
    bool IsBool() const   { return type == Type::Bool; }
    bool IsNumber() const { return type == Type::Number; }
    bool IsString() const { return type == Type::String; }
    bool IsArray() const  { return type == Type::Array; }
    bool IsObject() const { return type == Type::Object; }

    const JsonValue* Find(const char* key) const {
        if (type != Type::Object || !key) return nullptr;
        for (const auto& kv : objVal) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    std::string GetString(const char* key, const std::string& def = "") const {
        const JsonValue* v = Find(key);
        if (v && v->IsString()) return v->strVal;
        return def;
    }

    double GetDouble(const char* key, double def = 0.0) const {
        const JsonValue* v = Find(key);
        if (v && v->IsNumber()) return v->numVal;
        return def;
    }

    int GetInt(const char* key, int def = 0) const {
        const JsonValue* v = Find(key);
        if (v && v->IsNumber()) return static_cast<int>(llround(v->numVal));
        return def;
    }

    bool GetBool(const char* key, bool def = false) const {
        const JsonValue* v = Find(key);
        if (v && v->IsBool()) return v->boolVal;
        return def;
    }
};

namespace JsonDetail {

struct Parser {
    const std::string& src;
    size_t pos = 0;
    size_t line = 1;
    size_t col = 1;
    std::string* err = nullptr;

    Parser(const std::string& s, std::string* e) : src(s), err(e) {
        if (src.size() >= 3 &&
            static_cast<unsigned char>(src[0]) == 0xEF &&
            static_cast<unsigned char>(src[1]) == 0xBB &&
            static_cast<unsigned char>(src[2]) == 0xBF) {
            pos = 3;
        }
    }

    bool Fail(const char* msg) {
        if (err && err->empty()) {
            char buf[256];
            snprintf(buf, sizeof(buf), "JSON error at line %zu, col %zu: %s", line, col, msg);
            *err = buf;
        }
        return false;
    }

    bool AtEnd() const { return pos >= src.size(); }

    char Peek() const { return AtEnd() ? '\0' : src[pos]; }

    char Advance() {
        char c = src[pos++];
        if (c == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
        return c;
    }

    void SkipWhitespace() {
        while (!AtEnd()) {
            char c = src[pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                Advance();
            } else {
                break;
            }
        }
    }

    bool MatchLiteral(const char* lit) {
        size_t len = strlen(lit);
        if (pos + len > src.size()) return false;
        if (memcmp(src.data() + pos, lit, len) != 0) return false;
        for (size_t i = 0; i < len; ++i) Advance();
        return true;
    }

    bool ParseHex4(uint32_t& out) {
        if (pos + 4 > src.size()) return Fail("incomplete \\uXXXX escape");
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = Advance();
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t>(10 + (c - 'a'));
            else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t>(10 + (c - 'A'));
            else return Fail("invalid hex digit in \\uXXXX escape");
        }
        out = val;
        return true;
    }

    static void AppendUtf8(std::string& dst, uint32_t cp) {
        if (cp <= 0x7F) {
            dst.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            dst.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            dst.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            dst.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool ParseString(std::string& out) {
        out.clear();
        if (Peek() != '"') return Fail("expected '\"'");
        Advance();

        while (!AtEnd()) {
            char c = Advance();
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) {
                return Fail("unescaped control character in string");
            }
            if (c == '\\') {
                if (AtEnd()) return Fail("unterminated escape sequence");
                char esc = Advance();
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!ParseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (pos + 2 > src.size() || src[pos] != '\\' || src[pos + 1] != 'u') {
                                return Fail("expected low surrogate after high surrogate");
                            }
                            Advance();
                            Advance();
                            uint32_t low = 0;
                            if (!ParseHex4(low)) return false;
                            if (low < 0xDC00 || low > 0xDFFF) {
                                return Fail("invalid low surrogate code unit");
                            }
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                            return Fail("unexpected lone low surrogate");
                        }
                        AppendUtf8(out, cp);
                        break;
                    }
                    default:
                        return Fail("invalid escape character");
                }
            } else {
                out.push_back(c);
            }
        }
        return Fail("unterminated string");
    }

    bool ParseNumber(double& out) {
        size_t start = pos;
        if (Peek() == '-') Advance();
        if (AtEnd()) return Fail("expected digit in number");

        if (Peek() == '0') {
            Advance();
            if (!AtEnd() && isdigit(static_cast<unsigned char>(Peek()))) {
                return Fail("leading zero not allowed in JSON number");
            }
        } else if (isdigit(static_cast<unsigned char>(Peek()))) {
            while (!AtEnd() && isdigit(static_cast<unsigned char>(Peek()))) Advance();
        } else {
            return Fail("expected digit in number");
        }

        if (!AtEnd() && Peek() == '.') {
            Advance();
            if (AtEnd() || !isdigit(static_cast<unsigned char>(Peek()))) {
                return Fail("expected digit after decimal point");
            }
            while (!AtEnd() && isdigit(static_cast<unsigned char>(Peek()))) Advance();
        }

        if (!AtEnd() && (Peek() == 'e' || Peek() == 'E')) {
            Advance();
            if (!AtEnd() && (Peek() == '+' || Peek() == '-')) Advance();
            if (AtEnd() || !isdigit(static_cast<unsigned char>(Peek()))) {
                return Fail("expected digit in exponent");
            }
            while (!AtEnd() && isdigit(static_cast<unsigned char>(Peek()))) Advance();
        }

        std::string numStr = src.substr(start, pos - start);
        errno = 0;
        char* endPtr = nullptr;
        double val = strtod(numStr.c_str(), &endPtr);
        if (errno == ERANGE || endPtr != numStr.c_str() + numStr.size() || !std::isfinite(val)) {
            return Fail("invalid or out-of-range number");
        }
        out = val;
        return true;
    }

    bool ParseArray(JsonValue& out, int depth) {
        if (depth > 64) return Fail("maximum nesting depth exceeded");
        out = JsonValue();
        out.type = JsonValue::Type::Array;
        Advance(); // '['
        SkipWhitespace();
        if (Peek() == ']') {
            Advance();
            return true;
        }
        while (!AtEnd()) {
            JsonValue elem;
            if (!ParseValue(elem, depth + 1)) return false;
            out.arrVal.push_back(std::move(elem));
            SkipWhitespace();
            char c = Peek();
            if (c == ',') {
                Advance();
                SkipWhitespace();
                continue;
            }
            if (c == ']') {
                Advance();
                return true;
            }
            return Fail("expected ',' or ']' in array");
        }
        return Fail("unterminated array");
    }

    bool ParseObject(JsonValue& out, int depth) {
        if (depth > 64) return Fail("maximum nesting depth exceeded");
        out = JsonValue();
        out.type = JsonValue::Type::Object;
        Advance(); // '{'
        SkipWhitespace();
        if (Peek() == '}') {
            Advance();
            return true;
        }
        while (!AtEnd()) {
            SkipWhitespace();
            if (Peek() != '"') return Fail("expected string key in object");
            std::string key;
            if (!ParseString(key)) return false;
            SkipWhitespace();
            if (Peek() != ':') return Fail("expected ':' after object key");
            Advance();
            JsonValue val;
            if (!ParseValue(val, depth + 1)) return false;
            out.objVal.emplace_back(std::move(key), std::move(val));
            SkipWhitespace();
            char c = Peek();
            if (c == ',') {
                Advance();
                SkipWhitespace();
                continue;
            }
            if (c == '}') {
                Advance();
                return true;
            }
            return Fail("expected ',' or '}' in object");
        }
        return Fail("unterminated object");
    }

    bool ParseValue(JsonValue& out, int depth) {
        SkipWhitespace();
        if (AtEnd()) return Fail("unexpected end of input");
        char c = Peek();
        if (c == '{') return ParseObject(out, depth);
        if (c == '[') return ParseArray(out, depth);
        if (c == '"') {
            out = JsonValue();
            out.type = JsonValue::Type::String;
            return ParseString(out.strVal);
        }
        if (c == 't') {
            if (!MatchLiteral("true")) return Fail("invalid token");
            out = JsonValue();
            out.type = JsonValue::Type::Bool;
            out.boolVal = true;
            return true;
        }
        if (c == 'f') {
            if (!MatchLiteral("false")) return Fail("invalid token");
            out = JsonValue();
            out.type = JsonValue::Type::Bool;
            out.boolVal = false;
            return true;
        }
        if (c == 'n') {
            if (!MatchLiteral("null")) return Fail("invalid token");
            out = JsonValue();
            out.type = JsonValue::Type::Null;
            return true;
        }
        if (c == '-' || isdigit(static_cast<unsigned char>(c))) {
            out = JsonValue();
            out.type = JsonValue::Type::Number;
            return ParseNumber(out.numVal);
        }
        return Fail("unexpected character");
    }
};

} // namespace JsonDetail

inline bool ParseJson(const std::string& input, JsonValue& out, std::string& errOut) {
    errOut.clear();
    JsonDetail::Parser p(input, &errOut);
    if (!p.ParseValue(out, 0)) return false;
    p.SkipWhitespace();
    if (!p.AtEnd()) {
        return p.Fail("trailing characters after root value");
    }
    return true;
}

inline bool ParseJsonFile(const char* path, JsonValue& out, std::string& errOut) {
    errOut.clear();
    if (!path || !path[0]) {
        errOut = "empty file path";
        return false;
    }
    FILE* f = fopen(path, "rb");
    if (!f) {
        errOut = "failed to open file";
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        errOut = "failed to seek to end of file";
        return false;
    }
    long sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        errOut = "failed to determine file size";
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        errOut = "failed to rewind file";
        return false;
    }
    std::string data;
    data.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        size_t got = fread(&data[0], 1, static_cast<size_t>(sz), f);
        if (got != static_cast<size_t>(sz)) {
            fclose(f);
            errOut = "short read while loading file";
            return false;
        }
    }
    fclose(f);
    return ParseJson(data, out, errOut);
}
