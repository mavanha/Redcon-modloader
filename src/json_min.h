#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace json {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool bval = false;
    double nval = 0.0;
    std::string sval;
    std::vector<Value> aval;
    std::map<std::string, Value> oval;

    bool is_null() const { return type == Type::Null; }
    bool is_bool() const { return type == Type::Bool; }
    bool is_number() const { return type == Type::Number; }
    bool is_string() const { return type == Type::String; }
    bool is_array() const { return type == Type::Array; }
    bool is_object() const { return type == Type::Object; }

    bool has(const std::string& key) const {
        return type == Type::Object && oval.find(key) != oval.end();
    }

    const Value& get(const std::string& key) const {
        static const Value kNull;
        if (type != Type::Object) return kNull;
        auto it = oval.find(key);
        return (it != oval.end()) ? it->second : kNull;
    }

    std::string as_string(const std::string& def = "") const {
        return type == Type::String ? sval : def;
    }

    int as_int(int def = 0) const {
        return type == Type::Number ? static_cast<int>(nval) : def;
    }

    bool as_bool(bool def = false) const {
        return type == Type::Bool ? bval : def;
    }
};

class Parser {
public:
    explicit Parser(const std::string& src) : s_(src), pos_(0) {}

    bool parse(Value& out, std::string& err) {
        skip_ws();
        if (!parse_value(out, err)) return false;
        skip_ws();
        if (pos_ != s_.size()) {
            err = "Trailing characters after JSON root";
            return false;
        }
        return true;
    }

private:
    const std::string& s_;
    size_t pos_;

    void skip_ws() {
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else if (c == '/' && pos_ + 1 < s_.size() && s_[pos_ + 1] == '/') {
                pos_ += 2;
                while (pos_ < s_.size() && s_[pos_] != '\n') ++pos_;
            } else if (c == '/' && pos_ + 1 < s_.size() && s_[pos_ + 1] == '*') {
                pos_ += 2;
                while (pos_ + 1 < s_.size() && !(s_[pos_] == '*' && s_[pos_ + 1] == '/')) ++pos_;
                if (pos_ + 1 < s_.size()) pos_ += 2;
            } else {
                break;
            }
        }
    }

    bool parse_value(Value& out, std::string& err) {
        skip_ws();
        if (pos_ >= s_.size()) {
            err = "Unexpected end of JSON";
            return false;
        }
        char c = s_[pos_];
        if (c == '{') return parse_object(out, err);
        if (c == '[') return parse_array(out, err);
        if (c == '"') return parse_string(out, err);
        if (c == 't' || c == 'f') return parse_bool(out, err);
        if (c == 'n') return parse_null(out, err);
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number(out, err);
        err = std::string("Unexpected character: ") + c;
        return false;
    }

    bool parse_null(Value& out, std::string& err) {
        if (s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out = Value();
            out.type = Type::Null;
            return true;
        }
        err = "Invalid token (expected null)";
        return false;
    }

    bool parse_bool(Value& out, std::string& err) {
        if (s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out = Value();
            out.type = Type::Bool;
            out.bval = true;
            return true;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out = Value();
            out.type = Type::Bool;
            out.bval = false;
            return true;
        }
        err = "Invalid boolean token";
        return false;
    }

    bool parse_number(Value& out, std::string& err) {
        const char* start = s_.c_str() + pos_;
        char* end = nullptr;
        double val = std::strtod(start, &end);
        if (end == start) {
            err = "Invalid number";
            return false;
        }
        pos_ = static_cast<size_t>(end - s_.c_str());
        out = Value();
        out.type = Type::Number;
        out.nval = val;
        return true;
    }

    bool parse_string_raw(std::string& out, std::string& err) {
        if (pos_ >= s_.size() || s_[pos_] != '"') {
            err = "Expected '\"'";
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    err = "Unterminated escape sequence";
                    return false;
                }
                char esc = s_[pos_++];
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
                        if (pos_ + 4 > s_.size()) {
                            err = "Invalid \\u escape";
                            return false;
                        }
                        unsigned int cp = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = s_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (h - 'A' + 10);
                            else { err = "Invalid hex digit in \\u"; return false; }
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
                    default:
                        err = std::string("Unknown escape: \\") + esc;
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated string";
        return false;
    }

    bool parse_string(Value& out, std::string& err) {
        out = Value();
        out.type = Type::String;
        return parse_string_raw(out.sval, err);
    }

    bool parse_array(Value& out, std::string& err) {
        ++pos_; // skip '['
        out = Value();
        out.type = Type::Array;
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            Value elem;
            if (!parse_value(elem, err)) return false;
            out.aval.push_back(std::move(elem));
            skip_ws();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                skip_ws();
                if (pos_ < s_.size() && s_[pos_] == ']') { // allow trailing comma
                    ++pos_;
                    return true;
                }
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            err = "Expected ',' or ']' in array";
            return false;
        }
        err = "Unterminated array";
        return false;
    }

    bool parse_object(Value& out, std::string& err) {
        ++pos_; // skip '{'
        out = Value();
        out.type = Type::Object;
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            skip_ws();
            std::string key;
            if (!parse_string_raw(key, err)) return false;
            skip_ws();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "Expected ':' after object key";
                return false;
            }
            ++pos_;
            Value val;
            if (!parse_value(val, err)) return false;
            out.oval[std::move(key)] = std::move(val);
            skip_ws();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                skip_ws();
                if (pos_ < s_.size() && s_[pos_] == '}') { // allow trailing comma
                    ++pos_;
                    return true;
                }
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            err = "Expected ',' or '}' in object";
            return false;
        }
        err = "Unterminated object";
        return false;
    }
};

inline bool parse(const std::string& src, Value& out, std::string& err) {
    Parser p(src);
    return p.parse(out, err);
}

} // namespace json
