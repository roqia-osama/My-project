#pragma once

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ecc::json {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool boolVal = false;
    double numVal = 0.0;
    bool isInteger = false;
    int64_t intVal = 0;
    std::string strVal;
    std::vector<Value> arrVal;
    std::map<std::string, Value> objVal;

    static Value makeNull() { return Value{}; }
    static Value makeBool(bool b) { Value v; v.type = Type::Bool; v.boolVal = b; return v; }
    static Value makeNumber(double d) { Value v; v.type = Type::Number; v.numVal = d; return v; }
    static Value makeInt(int64_t i) { Value v; v.type = Type::Number; v.numVal = static_cast<double>(i); v.isInteger = true; v.intVal = i; return v; }
    static Value makeString(std::string s) { Value v; v.type = Type::String; v.strVal = std::move(s); return v; }
    static Value makeArray() { Value v; v.type = Type::Array; return v; }
    static Value makeObject() { Value v; v.type = Type::Object; return v; }

    bool isNull() const { return type == Type::Null; }
    bool isBool() const { return type == Type::Bool; }
    bool isNumber() const { return type == Type::Number; }
    bool isString() const { return type == Type::String; }
    bool isArray() const { return type == Type::Array; }
    bool isObject() const { return type == Type::Object; }

    const Value* get(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        auto it = objVal.find(key);
        return it == objVal.end() ? nullptr : &it->second;
    }

    std::string getString(const std::string& key, const std::string& def = "") const {
        const auto* v = get(key);
        return (v && v->isString()) ? v->strVal : def;
    }

    double getNumber(const std::string& key, double def = 0.0) const {
        const auto* v = get(key);
        return (v && v->isNumber()) ? v->numVal : def;
    }

    bool getBool(const std::string& key, bool def = false) const {
        const auto* v = get(key);
        return (v && v->isBool()) ? v->boolVal : def;
    }
};

inline std::string escapeString(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('\"');
    return out;
}

inline std::string stringify(const Value& v) {
    switch (v.type) {
        case Type::Null: return "null";
        case Type::Bool: return v.boolVal ? "true" : "false";
        case Type::Number: {
            if (v.isInteger) return std::to_string(v.intVal);
            if (!std::isfinite(v.numVal)) return "0";
            std::ostringstream oss;
            oss << v.numVal;
            return oss.str();
        }
        case Type::String: return escapeString(v.strVal);
        case Type::Array: {
            std::string out = "[";
            for (size_t i = 0; i < v.arrVal.size(); ++i) {
                if (i > 0) out += ",";
                out += stringify(v.arrVal[i]);
            }
            out += "]";
            return out;
        }
        case Type::Object: {
            std::string out = "{";
            bool first = true;
            for (const auto& [k, val] : v.objVal) {
                if (!first) out += ",";
                first = false;
                out += escapeString(k) + ":" + stringify(val);
            }
            out += "}";
            return out;
        }
    }
    return "null";
}

class Parser {
public:
    explicit Parser(const std::string& src) : src_(src), pos_(0) {}

    Value parse() {
        skipWs();
        Value v = parseValue();
        skipWs();
        if (pos_ != src_.size()) {
            throw std::runtime_error("Unexpected trailing characters in JSON");
        }
        return v;
    }

private:
    const std::string& src_;
    size_t pos_;

    void skipWs() {
        while (pos_ < src_.size() && (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\n' || src_[pos_] == '\r')) {
            ++pos_;
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) throw std::runtime_error("Unexpected end of JSON");
        return src_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    void appendUtf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    uint32_t parseHex4() {
        if (pos_ + 4 > src_.size()) throw std::runtime_error("Invalid unicode escape");
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = src_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= (c - '0');
            else if (c >= 'a' && c <= 'f') val |= (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= (c - 'A' + 10);
            else throw std::runtime_error("Invalid hex digit");
        }
        return val;
    }

    std::string parseString() {
        if (get() != '"') throw std::runtime_error("Expected '\"'");
        std::string out;
        while (true) {
            char c = get();
            if (c == '"') break;
            if (c == '\\') {
                char e = get();
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = parseHex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                            pos_ += 2;
                            uint32_t low = parseHex4();
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: throw std::runtime_error("Invalid escape");
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    Value parseNumber() {
        size_t start = pos_;
        bool isFloat = false;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            throw std::runtime_error("Invalid number");
        }
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
        if (pos_ < src_.size() && src_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw std::runtime_error("Invalid decimal number");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw std::runtime_error("Invalid exponent");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
        }
        std::string token = src_.substr(start, pos_ - start);
        Value v;
        v.type = Type::Number;
        v.numVal = std::stod(token);
        if (!isFloat) {
            try {
                v.intVal = std::stoll(token);
                v.isInteger = true;
            } catch (...) {
                v.isInteger = false;
            }
        }
        return v;
    }

    Value parseValue() {
        skipWs();
        char c = peek();
        if (c == '"') return Value::makeString(parseString());
        if (c == '{') {
            get();
            Value obj = Value::makeObject();
            skipWs();
            if (peek() == '}') { get(); return obj; }
            while (true) {
                skipWs();
                std::string key = parseString();
                skipWs();
                if (get() != ':') throw std::runtime_error("Expected ':'");
                obj.objVal[key] = parseValue();
                skipWs();
                char next = get();
                if (next == '}') break;
                if (next != ',') throw std::runtime_error("Expected ',' or '}'");
            }
            return obj;
        }
        if (c == '[') {
            get();
            Value arr = Value::makeArray();
            skipWs();
            if (peek() == ']') { get(); return arr; }
            while (true) {
                arr.arrVal.push_back(parseValue());
                skipWs();
                char next = get();
                if (next == ']') break;
                if (next != ',') throw std::runtime_error("Expected ',' or ']'");
            }
            return arr;
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) { pos_ += 4; return Value::makeBool(true); }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) { pos_ += 5; return Value::makeBool(false); }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) { pos_ += 4; return Value::makeNull(); }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNumber();
        throw std::runtime_error("Unexpected character in JSON");
    }
};

inline Value parse(const std::string& src) {
    return Parser(src).parse();
}

} // namespace ecc::json
