#ifndef ORBIT_JSON_VALUE_H
#define ORBIT_JSON_VALUE_H

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

class JsonValue {
public:
    enum Type { Null, Boolean, Number, String, Object, Array };

    Type type = Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::map<std::string, JsonValue> object;
    std::vector<JsonValue> array;

    const JsonValue &get(const std::string &key) const {
        static const JsonValue empty;
        auto it = object.find(key);
        return it == object.end() ? empty : it->second;
    }

    std::string stringOr(const std::string &fallback = "") const {
        return type == String ? string : fallback;
    }

    bool truthy() const {
        return type == Boolean && boolean;
    }

    static bool parse(const std::string &input, JsonValue &output) {
        Parser parser(input);
        return parser.value(output) && parser.atEnd();
    }

private:
    class Parser {
    public:
        explicit Parser(const std::string &source) : source_(source), pos_(0) {}

        bool atEnd() {
            whitespace();
            return pos_ == source_.size();
        }

        bool value(JsonValue &out) {
            whitespace();
            if (pos_ >= source_.size()) return false;
            char c = source_[pos_];
            if (c == '{') return object(out);
            if (c == '[') return array(out);
            if (c == '"') {
                out.type = String;
                return quoted(out.string);
            }
            if (c == 't' && literal("true")) {
                out.type = Boolean;
                out.boolean = true;
                return true;
            }
            if (c == 'f' && literal("false")) {
                out.type = Boolean;
                return true;
            }
            if (c == 'n' && literal("null")) return true;
            return number(out);
        }

    private:
        const std::string &source_;
        size_t pos_;

        void whitespace() {
            while (pos_ < source_.size() &&
                   std::isspace(static_cast<unsigned char>(source_[pos_]))) {
                ++pos_;
            }
        }

        bool literal(const char *text) {
            size_t length = std::char_traits<char>::length(text);
            if (source_.compare(pos_, length, text) != 0) return false;
            pos_ += length;
            return true;
        }

        bool quoted(std::string &out) {
            if (source_[pos_++] != '"') return false;
            while (pos_ < source_.size()) {
                char c = source_[pos_++];
                if (c == '"') return true;
                if (static_cast<unsigned char>(c) < 0x20) return false;
                if (c != '\\') {
                    out.push_back(c);
                    continue;
                }
                if (pos_ >= source_.size()) return false;
                c = source_[pos_++];
                switch (c) {
                    case '"': case '\\': case '/': out.push_back(c); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t codepoint;
                        if (!unicodeEscape(codepoint)) return false;
                        if (codepoint >= 0xD800 && codepoint <= 0xDBFF) {
                            if (pos_ + 2 > source_.size() ||
                                source_[pos_] != '\\' || source_[pos_ + 1] != 'u') {
                                return false;
                            }
                            pos_ += 2;
                            uint32_t low;
                            if (!unicodeEscape(low) || low < 0xDC00 || low > 0xDFFF) {
                                return false;
                            }
                            codepoint = 0x10000 + ((codepoint - 0xD800) << 10) +
                                        (low - 0xDC00);
                        } else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) {
                            return false;
                        }
                        appendUtf8(out, codepoint);
                        break;
                    }
                    default: return false;
                }
            }
            return false;
        }

        bool unicodeEscape(uint32_t &codepoint) {
            if (pos_ + 4 > source_.size()) return false;
            codepoint = 0;
            for (int i = 0; i < 4; ++i) {
                unsigned char c = static_cast<unsigned char>(source_[pos_++]);
                codepoint <<= 4;
                if (c >= '0' && c <= '9') codepoint |= c - '0';
                else if (c >= 'a' && c <= 'f') codepoint |= c - 'a' + 10;
                else if (c >= 'A' && c <= 'F') codepoint |= c - 'A' + 10;
                else return false;
            }
            return true;
        }

        static void appendUtf8(std::string &out, uint32_t codepoint) {
            if (codepoint <= 0x7F) {
                out.push_back(static_cast<char>(codepoint));
            } else if (codepoint <= 0x7FF) {
                out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
                out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
            } else if (codepoint <= 0xFFFF) {
                out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
                out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
                out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
            }
        }

        bool object(JsonValue &out) {
            ++pos_;
            out.type = Object;
            whitespace();
            if (pos_ < source_.size() && source_[pos_] == '}') {
                ++pos_;
                return true;
            }
            while (pos_ < source_.size()) {
                whitespace();
                std::string key;
                if (pos_ >= source_.size() || source_[pos_] != '"' || !quoted(key)) return false;
                whitespace();
                if (pos_ >= source_.size() || source_[pos_++] != ':') return false;
                JsonValue child;
                if (!value(child)) return false;
                out.object[key] = child;
                whitespace();
                if (pos_ >= source_.size()) return false;
                char separator = source_[pos_++];
                if (separator == '}') return true;
                if (separator != ',') return false;
            }
            return false;
        }

        bool array(JsonValue &out) {
            ++pos_;
            out.type = Array;
            whitespace();
            if (pos_ < source_.size() && source_[pos_] == ']') {
                ++pos_;
                return true;
            }
            while (pos_ < source_.size()) {
                JsonValue child;
                if (!value(child)) return false;
                out.array.push_back(child);
                whitespace();
                if (pos_ >= source_.size()) return false;
                char separator = source_[pos_++];
                if (separator == ']') return true;
                if (separator != ',') return false;
            }
            return false;
        }

        bool number(JsonValue &out) {
            const char *start = source_.c_str() + pos_;
            char *end = nullptr;
            out.number = std::strtod(start, &end);
            if (end == start) return false;
            pos_ += static_cast<size_t>(end - start);
            out.type = Number;
            return true;
        }
    };
};

#endif
