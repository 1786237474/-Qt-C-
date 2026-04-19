#include "request_parser.h"

#include <cctype>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

enum class JsonType {
    String,
    Number,
    ArrayString,
    Boolean,
    Null,
    Other
};

struct JsonValue {
    JsonType type = JsonType::Other;
    std::string stringValue;
    uint64_t numberValue = 0;
    bool boolValue = false;
    std::vector<std::string> stringArray;
};

void skipWs(const std::string& s, size_t& i) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])) != 0) {
        ++i;
    }
}

bool parseHex4(const std::string& s, size_t& i, uint16_t& out) {
    if (i + 4 > s.size()) return false;
    uint16_t v = 0;
    for (size_t k = 0; k < 4; ++k) {
        const char c = s[i + k];
        v <<= 4;
        if (c >= '0' && c <= '9') {
            v = static_cast<uint16_t>(v + (c - '0'));
        } else if (c >= 'a' && c <= 'f') {
            v = static_cast<uint16_t>(v + (10 + c - 'a'));
        } else if (c >= 'A' && c <= 'F') {
            v = static_cast<uint16_t>(v + (10 + c - 'A'));
        } else {
            return false;
        }
    }
    i += 4;
    out = v;
    return true;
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

bool parseStringLiteral(const std::string& s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size()) {
        const char c = s[i++];
        if (c == '"') return true;
        if (c == '\\') {
            if (i >= s.size()) return false;
            const char esc = s[i++];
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
                    uint16_t u = 0;
                    if (!parseHex4(s, i, u)) return false;
                    appendUtf8(out, u);
                    break;
                }
                default:
                    return false;
            }
            continue;
        }
        if (static_cast<unsigned char>(c) < 0x20) return false;
        out.push_back(c);
    }
    return false;
}

bool parseUnsignedNumber(const std::string& s, size_t& i, uint64_t& out) {
    if (i >= s.size()) return false;
    if (s[i] == '-') return false;
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    uint64_t value = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])) != 0) {
        const uint64_t digit = static_cast<uint64_t>(s[i] - '0');
        if (value > (std::numeric_limits<uint64_t>::max() - digit) / 10) return false;
        value = value * 10 + digit;
        ++i;
    }
    if (i < s.size() && (s[i] == '.' || s[i] == 'e' || s[i] == 'E')) return false;
    out = value;
    return true;
}

bool parseBooleanLiteral(const std::string& s, size_t& i, bool& out) {
    if (s.compare(i, 4, "true") == 0) {
        i += 4;
        out = true;
        return true;
    }
    if (s.compare(i, 5, "false") == 0) {
        i += 5;
        out = false;
        return true;
    }
    return false;
}

bool parseNullLiteral(const std::string& s, size_t& i) {
    if (s.compare(i, 4, "null") != 0) return false;
    i += 4;
    return true;
}

bool skipJsonValue(const std::string& s, size_t& i);

bool parseArrayOfStrings(const std::string& s, size_t& i, std::vector<std::string>& out) {
    if (i >= s.size() || s[i] != '[') return false;
    ++i;
    skipWs(s, i);
    out.clear();
    if (i < s.size() && s[i] == ']') {
        ++i;
        return true;
    }

    while (i < s.size()) {
        skipWs(s, i);
        std::string v;
        if (!parseStringLiteral(s, i, v)) return false;
        out.push_back(std::move(v));
        skipWs(s, i);
        if (i < s.size() && s[i] == ',') {
            ++i;
            continue;
        }
        if (i < s.size() && s[i] == ']') {
            ++i;
            return true;
        }
        return false;
    }
    return false;
}

bool skipJsonObject(const std::string& s, size_t& i) {
    if (i >= s.size() || s[i] != '{') return false;
    ++i;
    skipWs(s, i);
    if (i < s.size() && s[i] == '}') {
        ++i;
        return true;
    }
    while (i < s.size()) {
        std::string key;
        if (!parseStringLiteral(s, i, key)) return false;
        skipWs(s, i);
        if (i >= s.size() || s[i] != ':') return false;
        ++i;
        skipWs(s, i);
        if (!skipJsonValue(s, i)) return false;
        skipWs(s, i);
        if (i < s.size() && s[i] == ',') {
            ++i;
            skipWs(s, i);
            continue;
        }
        if (i < s.size() && s[i] == '}') {
            ++i;
            return true;
        }
        return false;
    }
    return false;
}

bool skipJsonArray(const std::string& s, size_t& i) {
    if (i >= s.size() || s[i] != '[') return false;
    ++i;
    skipWs(s, i);
    if (i < s.size() && s[i] == ']') {
        ++i;
        return true;
    }
    while (i < s.size()) {
        if (!skipJsonValue(s, i)) return false;
        skipWs(s, i);
        if (i < s.size() && s[i] == ',') {
            ++i;
            skipWs(s, i);
            continue;
        }
        if (i < s.size() && s[i] == ']') {
            ++i;
            return true;
        }
        return false;
    }
    return false;
}

bool skipJsonNumber(const std::string& s, size_t& i) {
    size_t j = i;
    if (j < s.size() && s[j] == '-') ++j;
    if (j >= s.size() || !std::isdigit(static_cast<unsigned char>(s[j]))) return false;
    if (s[j] == '0') {
        ++j;
    } else {
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])) != 0) ++j;
    }
    if (j < s.size() && s[j] == '.') {
        ++j;
        if (j >= s.size() || !std::isdigit(static_cast<unsigned char>(s[j]))) return false;
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])) != 0) ++j;
    }
    if (j < s.size() && (s[j] == 'e' || s[j] == 'E')) {
        ++j;
        if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
        if (j >= s.size() || !std::isdigit(static_cast<unsigned char>(s[j]))) return false;
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])) != 0) ++j;
    }
    i = j;
    return true;
}

bool skipJsonValue(const std::string& s, size_t& i) {
    skipWs(s, i);
    if (i >= s.size()) return false;
    if (s[i] == '"') {
        std::string tmp;
        return parseStringLiteral(s, i, tmp);
    }
    if (s[i] == '{') return skipJsonObject(s, i);
    if (s[i] == '[') return skipJsonArray(s, i);
    if (s[i] == 't' || s[i] == 'f') {
        bool b = false;
        return parseBooleanLiteral(s, i, b);
    }
    if (s[i] == 'n') return parseNullLiteral(s, i);
    return skipJsonNumber(s, i);
}

bool parseTopLevelObject(const std::string& s, std::unordered_map<std::string, JsonValue>& out) {
    size_t i = 0;
    skipWs(s, i);
    if (i >= s.size() || s[i] != '{') return false;
    ++i;
    skipWs(s, i);
    out.clear();

    if (i < s.size() && s[i] == '}') {
        ++i;
        skipWs(s, i);
        return i == s.size();
    }

    while (i < s.size()) {
        std::string key;
        if (!parseStringLiteral(s, i, key)) return false;
        skipWs(s, i);
        if (i >= s.size() || s[i] != ':') return false;
        ++i;
        skipWs(s, i);
        if (i >= s.size()) return false;

        JsonValue value;
        if (s[i] == '"') {
            value.type = JsonType::String;
            if (!parseStringLiteral(s, i, value.stringValue)) return false;
        } else if (s[i] == '[') {
            size_t start = i;
            if (parseArrayOfStrings(s, i, value.stringArray)) {
                value.type = JsonType::ArrayString;
            } else {
                i = start;
                if (!skipJsonArray(s, i)) return false;
                value.type = JsonType::Other;
            }
        } else if (s[i] == '{') {
            if (!skipJsonObject(s, i)) return false;
            value.type = JsonType::Other;
        } else if (s[i] == 't' || s[i] == 'f') {
            value.type = JsonType::Boolean;
            if (!parseBooleanLiteral(s, i, value.boolValue)) return false;
        } else if (s[i] == 'n') {
            value.type = JsonType::Null;
            if (!parseNullLiteral(s, i)) return false;
        } else {
            value.type = JsonType::Number;
            if (!parseUnsignedNumber(s, i, value.numberValue)) return false;
        }
        out[key] = std::move(value);

        skipWs(s, i);
        if (i < s.size() && s[i] == ',') {
            ++i;
            skipWs(s, i);
            continue;
        }
        if (i < s.size() && s[i] == '}') {
            ++i;
            skipWs(s, i);
            return i == s.size();
        }
        return false;
    }
    return false;
}

const JsonValue* findField(const std::unordered_map<std::string, JsonValue>& obj, const char* key) {
    auto it = obj.find(key);
    if (it == obj.end()) return nullptr;
    return &it->second;
}

bool asNonEmptyString(const JsonValue* v, std::string& out) {
    if (v == nullptr || v->type != JsonType::String || v->stringValue.empty()) return false;
    out = v->stringValue;
    return true;
}

bool asString(const JsonValue* v, std::string& out) {
    if (v == nullptr || v->type != JsonType::String) return false;
    out = v->stringValue;
    return true;
}

bool asUint64(const JsonValue* v, uint64_t& out) {
    if (v == nullptr || v->type != JsonType::Number) return false;
    out = v->numberValue;
    return true;
}

}  // namespace

namespace protocol {

bool RequestParser::parseRegister(const std::string& payload, RegisterReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asNonEmptyString(findField(obj, "account"), out.account) &&
           asNonEmptyString(findField(obj, "password"), out.password) &&
           asNonEmptyString(findField(obj, "nickname"), out.nickname);
}

bool RequestParser::parseLogin(const std::string& payload, LoginReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asNonEmptyString(findField(obj, "account"), out.account) &&
           asNonEmptyString(findField(obj, "password"), out.password);
}

bool RequestParser::parseHistory(const std::string& payload, HistoryReq& out) {
    out = HistoryReq{};
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    if (!asUint64(findField(obj, "conversation_id"), out.conversationId)) return false;
    if (out.conversationId == 0) return false;

    if (const JsonValue* before = findField(obj, "before_message_id")) {
        if (!asUint64(before, out.beforeMessageId)) return false;
    } else {
        out.beforeMessageId = 0;
    }

    if (const JsonValue* limit = findField(obj, "limit")) {
        uint64_t value = 0;
        if (!asUint64(limit, value)) return false;
        if (value > static_cast<uint64_t>(std::numeric_limits<int>::max())) return false;
        out.limit = static_cast<int>(value);
    } else {
        out.limit = 30;
    }
    if (out.limit <= 0) out.limit = 30;
    if (out.limit > 100) out.limit = 100;
    return true;
}

bool RequestParser::parseFriendAdd(const std::string& payload, FriendAddReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asNonEmptyString(findField(obj, "friend_account"), out.friendAccount);
}

bool RequestParser::parseGroupCreate(const std::string& payload, GroupCreateReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    if (!asNonEmptyString(findField(obj, "group_name"), out.groupName)) return false;
    out.memberAccounts.clear();
    if (const JsonValue* members = findField(obj, "member_accounts")) {
        if (members->type != JsonType::ArrayString) return false;
        for (const auto& account : members->stringArray) {
            if (account.empty()) return false;
            out.memberAccounts.push_back(account);
        }
    }
    return true;
}

bool RequestParser::parseGroupInvite(const std::string& payload, GroupInviteReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    if (!asUint64(findField(obj, "conversation_id"), out.conversationId)) return false;
    const JsonValue* members = findField(obj, "member_accounts");
    if (members == nullptr || members->type != JsonType::ArrayString) return false;
    out.memberAccounts.clear();
    for (const auto& account : members->stringArray) {
        if (account.empty()) return false;
        out.memberAccounts.push_back(account);
    }
    return out.conversationId != 0 && !out.memberAccounts.empty();
}

bool RequestParser::parseGroupRename(const std::string& payload, GroupRenameReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asUint64(findField(obj, "conversation_id"), out.conversationId) &&
           out.conversationId != 0 &&
           asNonEmptyString(findField(obj, "title"), out.title);
}

bool RequestParser::parseMarkRead(const std::string& payload, MarkReadReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asUint64(findField(obj, "conversation_id"), out.conversationId) && out.conversationId != 0;
}

bool RequestParser::parseChat(const std::string& payload, ChatReq& out) {
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    const JsonValue* kindField = findField(obj, "kind");
    if (kindField == nullptr || kindField->type != JsonType::String) return false;
    const std::string& kind = kindField->stringValue;
    if (kind == "direct") {
        if (!asNonEmptyString(findField(obj, "peer_account"), out.peerAccount)) return false;
        if (!asNonEmptyString(findField(obj, "content"), out.content)) return false;
        out.kind = ChatKind::Direct;
        return true;
    }
    if (kind == "group") {
        if (!asUint64(findField(obj, "conversation_id"), out.conversationId)) return false;
        if (out.conversationId == 0) return false;
        if (!asNonEmptyString(findField(obj, "content"), out.content)) return false;
        out.kind = ChatKind::Group;
        return true;
    }
    return false;
}

bool RequestParser::parseProfileGet(const std::string& payload, ProfileGetReq& out) {
    out = ProfileGetReq{};
    std::unordered_map<std::string, JsonValue> obj;
    return parseTopLevelObject(payload, obj);
}

bool RequestParser::parseProfileUpdate(const std::string& payload, ProfileUpdateReq& out) {
    out = ProfileUpdateReq{};
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;

    if (const JsonValue* v = findField(obj, "nickname")) {
        if (!asString(v, out.nickname)) return false;
        out.hasNickname = true;
    }
    if (const JsonValue* v = findField(obj, "signature")) {
        if (!asString(v, out.signature)) return false;
        out.hasSignature = true;
    }
    if (const JsonValue* v = findField(obj, "avatar_url")) {
        if (!asString(v, out.avatarUrl)) return false;
        out.hasAvatarUrl = true;
    }
    if (const JsonValue* v = findField(obj, "gender")) {
        if (!asString(v, out.gender)) return false;
        out.hasGender = true;
    }
    if (const JsonValue* v = findField(obj, "birthday")) {
        if (!asString(v, out.birthday)) return false;
        out.hasBirthday = true;
    }
    if (const JsonValue* v = findField(obj, "country")) {
        if (!asString(v, out.country)) return false;
        out.hasCountry = true;
    }
    if (const JsonValue* v = findField(obj, "province")) {
        if (!asString(v, out.province)) return false;
        out.hasProvince = true;
    }
    if (const JsonValue* v = findField(obj, "city")) {
        if (!asString(v, out.city)) return false;
        out.hasCity = true;
    }

    return out.hasNickname || out.hasSignature || out.hasAvatarUrl || out.hasGender ||
           out.hasBirthday || out.hasCountry || out.hasProvince || out.hasCity;
}

bool RequestParser::parseAvatarUpload(const std::string& payload, AvatarUploadReq& out) {
    out = AvatarUploadReq{};
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    if (!asNonEmptyString(findField(obj, "file_name"), out.fileName)) return false;
    if (!asNonEmptyString(findField(obj, "mime_type"), out.mimeType)) return false;
    if (!asNonEmptyString(findField(obj, "content_base64"), out.contentBase64)) return false;
    return out.mimeType == "image/png" ||
           out.mimeType == "image/jpeg" ||
           out.mimeType == "image/webp";
}

bool RequestParser::parseGroupProfileGet(const std::string& payload, GroupProfileGetReq& out) {
    out = GroupProfileGetReq{};
    std::unordered_map<std::string, JsonValue> obj;
    if (!parseTopLevelObject(payload, obj)) return false;
    return asUint64(findField(obj, "conversation_id"), out.conversationId) && out.conversationId != 0;
}

}  // namespace protocol
