#include "simple_json.h"

namespace simple_json {

std::string escape(const std::string& s) {
    static const char* HEX = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 8);

    for (unsigned char ch : s) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (ch < 0x20) {
                    out += "\\u00";
                    out.push_back(HEX[(ch >> 4) & 0x0F]);
                    out.push_back(HEX[ch & 0x0F]);
                } else {
                    out.push_back(static_cast<char>(ch));
                }
                break;
        }
    }

    return out;
}

std::string str(const std::string& s) {
    return "\"" + escape(s) + "\"";
}

std::string num(uint64_t v) {
    return std::to_string(v);
}

std::string num(int v) {
    return std::to_string(v);
}

std::string boolean(bool v) {
    return v ? "true" : "false";
}

std::string nullv() {
    return "null";
}

std::string obj(const std::vector<Field>& fields) {
    std::string out = "{";
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) out += ",";
        out += str(fields[i].first);
        out += ":";
        out += fields[i].second;
    }
    out += "}";
    return out;
}

std::string arr(const std::vector<std::string>& items) {
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += ",";
        out += items[i];
    }
    out += "]";
    return out;
}

}  // namespace simple_json
