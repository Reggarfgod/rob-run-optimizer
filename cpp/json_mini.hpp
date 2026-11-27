#pragma once

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace json_mini {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool bool_val = false;
    double num_val = 0.0;
    bool is_int = false;
    int64_t int_val = 0;
    std::string str_val;
    std::vector<Value> arr_val;
    std::vector<std::pair<std::string, Value>> obj_val; // preserves insertion order

    static Value make_null() { return Value{}; }
    static Value make_bool(bool b) { Value v; v.type = Type::Bool; v.bool_val = b; return v; }
    static Value make_int(int64_t n) { Value v; v.type = Type::Number; v.is_int = true; v.int_val = n; v.num_val = static_cast<double>(n); return v; }
    static Value make_double(double d) { Value v; v.type = Type::Number; v.is_int = false; v.num_val = d; return v; }
    static Value make_string(std::string s) { Value v; v.type = Type::String; v.str_val = std::move(s); return v; }
    static Value make_array() { Value v; v.type = Type::Array; return v; }
    static Value make_object() { Value v; v.type = Type::Object; return v; }

    bool has(const std::string& key) const {
        if (type != Type::Object) return false;
        for (const auto& kv : obj_val) {
            if (kv.first == key) return true;
        }
        return false;
    }

    const Value* get(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        for (const auto& kv : obj_val) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    Value* get_mut(const std::string& key) {
        if (type != Type::Object) return nullptr;
        for (auto& kv : obj_val) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    void set(const std::string& key, Value val) {
        if (type != Type::Object) type = Type::Object;
        for (auto& kv : obj_val) {
            if (kv.first == key) {
                kv.second = std::move(val);
                return;
            }
        }
        obj_val.emplace_back(key, std::move(val));
    }
};

class Parser {
    const std::string& s_;
    size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n')) {
            ++pos_;
        }
    }

    char peek() {
        skip_ws();
        if (pos_ >= s_.size()) throw std::runtime_error("Unexpected end of JSON");
        return s_[pos_];
    }

    std::string parse_string() {
        if (s_[pos_] != '"') throw std::runtime_error("Expected '\"'");
        ++pos_;
        std::string out;
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return out;
            if (c == '\\') {
                if (pos_ >= s_.size()) throw std::runtime_error("Invalid escape");
                char e = s_[pos_++];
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
                        if (pos_ + 4 > s_.size()) throw std::runtime_error("Invalid \\u escape");
                        uint32_t cp = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = s_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (h - 'A' + 10);
                            else throw std::runtime_error("Invalid hex in \\u");
                        }
                        if (cp < 0x80) {
                            out.push_back(static_cast<char>(cp));
                        } else if (cp < 0x800) {
                            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                        break;
                    }
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated string");
    }

    Value parse_number() {
        size_t start = pos_;
        if (s_[pos_] == '-') ++pos_;
        bool has_dot_or_exp = false;
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (std::isdigit(static_cast<unsigned char>(c))) {
                ++pos_;
            } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                if (c == '-' && pos_ > start && s_[pos_ - 1] != 'e' && s_[pos_ - 1] != 'E') break;
                if (c == '+' && pos_ > start && s_[pos_ - 1] != 'e' && s_[pos_ - 1] != 'E') break;
                has_dot_or_exp = true;
                ++pos_;
            } else {
                break;
            }
        }
        std::string num_str = s_.substr(start, pos_ - start);
        if (!has_dot_or_exp) {
            try {
                int64_t iv = std::stoll(num_str);
                return Value::make_int(iv);
            } catch (...) { }
        }
        double dv = std::stod(num_str);
        return Value::make_double(dv);
    }

public:
    explicit Parser(const std::string& s) : s_(s) {
        // Skip UTF-8 BOM if present
        if (s_.size() >= 3 && static_cast<unsigned char>(s_[0]) == 0xEF &&
            static_cast<unsigned char>(s_[1]) == 0xBB && static_cast<unsigned char>(s_[2]) == 0xBF) {
            pos_ = 3;
        }
    }

    Value parse() {
        char c = peek();
        if (c == '{') {
            ++pos_;
            Value obj = Value::make_object();
            if (peek() == '}') { ++pos_; return obj; }
            while (true) {
                skip_ws();
                std::string k = parse_string();
                if (peek() != ':') throw std::runtime_error("Expected ':'");
                ++pos_;
                Value v = parse();
                obj.obj_val.emplace_back(std::move(k), std::move(v));
                char next = peek();
                if (next == '}') { ++pos_; break; }
                if (next != ',') throw std::runtime_error("Expected ',' or '}'");
                ++pos_;
            }
            return obj;
        }
        if (c == '[') {
            ++pos_;
            Value arr = Value::make_array();
            if (peek() == ']') { ++pos_; return arr; }
            while (true) {
                arr.arr_val.push_back(parse());
                char next = peek();
                if (next == ']') { ++pos_; break; }
                if (next != ',') throw std::runtime_error("Expected ',' or ']'");
                ++pos_;
            }
            return arr;
        }
        if (c == '"') return Value::make_string(parse_string());
        if (c == 't' && s_.compare(pos_, 4, "true") == 0) { pos_ += 4; return Value::make_bool(true); }
        if (c == 'f' && s_.compare(pos_, 5, "false") == 0) { pos_ += 5; return Value::make_bool(false); }
        if (c == 'n' && s_.compare(pos_, 4, "null") == 0) { pos_ += 4; return Value::make_null(); }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        throw std::runtime_error("Invalid JSON token");
    }
};

inline Value parse(const std::string& s) {
    Parser p(s);
    return p.parse();
}

inline void escape_str(std::string& out, const std::string& s) {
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
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

inline void dump_impl(const Value& v, std::string& out, bool pretty, int indent) {
    switch (v.type) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += (v.bool_val ? "true" : "false"); break;
        case Type::Number:
            if (v.is_int) {
                out += std::to_string(v.int_val);
            } else {
                std::ostringstream oss;
                oss << std::setprecision(9) << v.num_val;
                out += oss.str();
            }
            break;
        case Type::String:
            escape_str(out, v.str_val);
            break;
        case Type::Array: {
            out.push_back('[');
            for (size_t i = 0; i < v.arr_val.size(); ++i) {
                if (i > 0) out.push_back(',');
                if (pretty) { out.push_back('\n'); out.append((indent + 1) * 2, ' '); }
                dump_impl(v.arr_val[i], out, pretty, indent + 1);
            }
            if (pretty && !v.arr_val.empty()) { out.push_back('\n'); out.append(indent * 2, ' '); }
            out.push_back(']');
            break;
        }
        case Type::Object: {
            out.push_back('{');
            for (size_t i = 0; i < v.obj_val.size(); ++i) {
                if (i > 0) out.push_back(',');
                if (pretty) { out.push_back('\n'); out.append((indent + 1) * 2, ' '); }
                escape_str(out, v.obj_val[i].first);
                out += (pretty ? ": " : ":");
                dump_impl(v.obj_val[i].second, out, pretty, indent + 1);
            }
            if (pretty && !v.obj_val.empty()) { out.push_back('\n'); out.append(indent * 2, ' '); }
            out.push_back('}');
            break;
        }
    }
}

inline std::string dump(const Value& v, bool pretty = false) {
    std::string out;
    dump_impl(v, out, pretty, 0);
    return out;
}

} // namespace json_mini
