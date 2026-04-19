#include "profile_repository.h"

#include <sodium.h>

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "mysql_connection.h"
#include "simple_json.h"

namespace {

std::string mapGenderToText(unsigned gender) {
    if (gender == 1) return "male";
    if (gender == 2) return "female";
    return "unknown";
}

bool mapGenderToValue(const std::string& gender, unsigned& value) {
    if (gender == "unknown") {
        value = 0;
        return true;
    }
    if (gender == "male") {
        value = 1;
        return true;
    }
    if (gender == "female") {
        value = 2;
        return true;
    }
    return false;
}

bool querySingleProfile(MYSQL* conn,
                        const char* userTable,
                        uint64_t userId,
                        std::string& outJson,
                        std::string& reason) {
    std::string sql =
        "SELECT id, account, nickname, signature, avatar, avatar_path, gender, "
        "IFNULL(DATE_FORMAT(birthday, '%Y-%m-%d'), ''), country, province, city "
        "FROM ";
    sql += userTable;
    sql += " WHERE id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) {
        reason = mysql_error(conn);
        return false;
    }

    MysqlResult res(mysql_store_result(conn));
    if (!res.valid()) {
        reason = mysql_error(conn);
        return false;
    }

    MYSQL_ROW row = res.fetchRow();
    if (!row) {
        reason = "PROFILE_NOT_FOUND";
        return false;
    }

    unsigned long* lens = res.fetchLengths();
    auto col = [&](int idx) -> std::string {
        if (!row[idx]) return "";
        return std::string(row[idx], lens ? lens[idx] : std::strlen(row[idx]));
    };

    uint64_t id = row[0] ? static_cast<uint64_t>(std::strtoull(row[0], nullptr, 10)) : 0;
    const std::string account = col(1);
    const std::string nickname = col(2);
    const std::string signature = col(3);
    const std::string avatar = col(4);
    const std::string avatarPath = col(5);
    const unsigned gender = row[6] ? static_cast<unsigned>(std::strtoul(row[6], nullptr, 10)) : 0;
    const std::string birthday = col(7);
    const std::string country = col(8);
    const std::string province = col(9);
    const std::string city = col(10);

    const std::string avatarUrl = avatarPath.empty() ? avatar : avatarPath;

    outJson = simple_json::obj({
        {"user_id", simple_json::num(id)},
        {"account", simple_json::str(account)},
        {"nickname", simple_json::str(nickname)},
        {"signature", simple_json::str(signature)},
        {"avatar", simple_json::str(avatar)},
        {"avatar_url", simple_json::str(avatarUrl)},
        {"gender", simple_json::str(mapGenderToText(gender))},
        {"birthday", simple_json::str(birthday)},
        {"country", simple_json::str(country)},
        {"province", simple_json::str(province)},
        {"city", simple_json::str(city)},
    });
    reason.clear();
    return true;
}

std::string lowerCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool guessExtByMime(const std::string& mimeType, std::string& ext) {
    const std::string mime = lowerCopy(mimeType);
    if (mime == "image/png") {
        ext = "png";
        return true;
    }
    if (mime == "image/jpeg" || mime == "image/jpg") {
        ext = "jpg";
        return true;
    }
    if (mime == "image/webp") {
        ext = "webp";
        return true;
    }
    return false;
}

bool writeBinaryFile(const std::filesystem::path& path, const std::vector<unsigned char>& data) {
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    if (!data.empty()) {
        ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    return ofs.good();
}

std::string lowerExt(const std::string& ext) {
    std::string out = ext;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool isAllowedAvatarExt(const std::string& ext) {
    const std::string e = lowerExt(ext);
    return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".webp";
}

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool cleanupUserAvatarFiles(const std::filesystem::path& dir,
                            uint64_t userId,
                            const std::string& keepFile,
                            std::string& reason) {
    const std::string fixedPrefix = "user_" + std::to_string(userId) + ".";
    const std::string legacyPrefix = std::to_string(userId) + "_";

    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            reason = "AVATAR_UPLOAD_FAIL";
            return false;
        }
        if (!entry.is_regular_file()) continue;

        const std::string fileName = entry.path().filename().string();
        if (fileName == keepFile) continue;
        if (!isAllowedAvatarExt(entry.path().extension().string())) continue;

        const bool matched = startsWith(fileName, fixedPrefix) || startsWith(fileName, legacyPrefix);
        if (!matched) continue;

        std::error_code removeEc;
        std::filesystem::remove(entry.path(), removeEc);
        if (removeEc) {
            reason = "AVATAR_UPLOAD_FAIL";
            return false;
        }
    }

    return true;
}

}  // namespace

bool ProfileRepository::getUserProfile(uint64_t userId, std::string& outJson, std::string& reason) const {
    outJson.clear();
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    return querySingleProfile(conn.raw(), cfg_.table, userId, outJson, reason);
}

bool ProfileRepository::updateUserProfile(uint64_t userId,
                                          const protocol::ProfileUpdateReq& req,
                                          std::string& outJson,
                                          std::string& reason) const {
    outJson.clear();
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::vector<std::string> sets;

    auto pushEscaped = [&](const char* field, const std::string& value) {
        std::string esc;
        esc.resize(value.size() * 2 + 1);
        const unsigned long n = mysql_real_escape_string(
            conn.raw(), esc.data(), value.c_str(), static_cast<unsigned long>(value.size()));
        esc.resize(n);
        sets.push_back(std::string(field) + "='" + esc + "'");
    };

    if (req.hasNickname) pushEscaped("nickname", req.nickname);
    if (req.hasSignature) pushEscaped("signature", req.signature);
    if (req.hasAvatarUrl) pushEscaped("avatar_path", req.avatarUrl);
    if (req.hasBirthday) {
        if (req.birthday.empty()) {
            sets.push_back("birthday=NULL");
        } else {
            pushEscaped("birthday", req.birthday);
        }
    }
    if (req.hasCountry) pushEscaped("country", req.country);
    if (req.hasProvince) pushEscaped("province", req.province);
    if (req.hasCity) pushEscaped("city", req.city);
    if (req.hasGender) {
        unsigned v = 0;
        if (!mapGenderToValue(req.gender, v)) {
            reason = "INVALID_GENDER";
            return false;
        }
        sets.push_back("gender=" + std::to_string(v));
    }

    if (sets.empty()) {
        reason = "BAD_PAYLOAD";
        return false;
    }

    std::string sql = "UPDATE ";
    sql += cfg_.table;
    sql += " SET ";
    for (size_t i = 0; i < sets.size(); ++i) {
        if (i != 0) sql += ",";
        sql += sets[i];
    }
    sql += " WHERE id=";
    sql += std::to_string(userId);

    if (mysql_query(conn.raw(), sql.c_str()) != 0) {
        reason = "PROFILE_UPDATE_FAIL";
        return false;
    }

    if (mysql_affected_rows(conn.raw()) < 0) {
        reason = "PROFILE_UPDATE_FAIL";
        return false;
    }

    return querySingleProfile(conn.raw(), cfg_.table, userId, outJson, reason);
}

bool ProfileRepository::saveAvatar(uint64_t userId,
                                   const protocol::AvatarUploadReq& req,
                                   std::string& outJson,
                                   std::string& reason) const {
    outJson.clear();
    reason.clear();

    static constexpr size_t kMaxDecodedBytes = 2 * 1024 * 1024;

    std::string ext;
    if (!guessExtByMime(req.mimeType, ext)) {
        reason = "INVALID_AVATAR";
        return false;
    }

    std::vector<unsigned char> decoded(kMaxDecodedBytes);
    size_t decodedLen = 0;
    if (sodium_base642bin(decoded.data(),
                          decoded.size(),
                          req.contentBase64.c_str(),
                          req.contentBase64.size(),
                          nullptr,
                          &decodedLen,
                          nullptr,
                          sodium_base64_VARIANT_ORIGINAL) != 0) {
        reason = "INVALID_AVATAR";
        return false;
    }
    if (decodedLen == 0) {
        reason = "INVALID_AVATAR";
        return false;
    }
    decoded.resize(decodedLen);

    const std::string fileName = "user_" + std::to_string(userId) + "." + ext;
    const std::filesystem::path rel = std::filesystem::path("uploads") / "avatars" / fileName;
    const std::filesystem::path abs = std::filesystem::current_path() / rel;

    std::error_code ec;
    std::filesystem::create_directories(abs.parent_path(), ec);
    if (ec) {
        reason = "AVATAR_UPLOAD_FAIL";
        return false;
    }

    if (!cleanupUserAvatarFiles(abs.parent_path(), userId, fileName, reason)) {
        return false;
    }

    if (!writeBinaryFile(abs, decoded)) {
        reason = "AVATAR_UPLOAD_FAIL";
        return false;
    }

    const std::string avatarUrl = std::string("/") + rel.generic_string();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::string esc;
    esc.resize(avatarUrl.size() * 2 + 1);
    const unsigned long n = mysql_real_escape_string(
        conn.raw(), esc.data(), avatarUrl.c_str(), static_cast<unsigned long>(avatarUrl.size()));
    esc.resize(n);

    std::string sql = "UPDATE ";
    sql += cfg_.table;
    sql += " SET avatar_path='";
    sql += esc;
    sql += "' WHERE id=";
    sql += std::to_string(userId);

    if (mysql_query(conn.raw(), sql.c_str()) != 0) {
        reason = "AVATAR_UPLOAD_FAIL";
        return false;
    }

    outJson = simple_json::obj({
        {"avatar_url", simple_json::str(avatarUrl)},
    });
    return true;
}

bool ProfileRepository::getGroupProfile(uint64_t userId,
                                        uint64_t conversationId,
                                        std::string& outJson,
                                        std::string& reason) const {
    outJson.clear();
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    {
        std::string memberSql = "SELECT 1 FROM conversation_members WHERE conversation_id=";
        memberSql += std::to_string(conversationId);
        memberSql += " AND user_id=";
        memberSql += std::to_string(userId);
        memberSql += " LIMIT 1";

        if (mysql_query(conn.raw(), memberSql.c_str()) != 0) {
            reason = conn.lastError();
            return false;
        }
        MysqlResult memberRes(mysql_store_result(conn.raw()));
        if (!memberRes.valid()) {
            reason = conn.lastError();
            return false;
        }
        if (!memberRes.fetchRow()) {
            reason = "NOT_IN_GROUP";
            return false;
        }
    }

    std::string sql =
        "SELECT c.id, c.title, c.avatar, c.avatar_path, c.created_by, c.description, "
        "IFNULL(UNIX_TIMESTAMP(c.created_at),0), COUNT(cm.user_id) "
        "FROM conversations c "
        "LEFT JOIN conversation_members cm ON cm.conversation_id=c.id "
        "WHERE c.id=" + std::to_string(conversationId) + " AND c.type=2 "
        "GROUP BY c.id, c.title, c.avatar, c.avatar_path, c.created_by, c.description, c.created_at";

    if (mysql_query(conn.raw(), sql.c_str()) != 0) {
        reason = conn.lastError();
        return false;
    }

    MysqlResult res(mysql_store_result(conn.raw()));
    if (!res.valid()) {
        reason = conn.lastError();
        return false;
    }

    MYSQL_ROW row = res.fetchRow();
    if (!row) {
        reason = "GROUP_NOT_FOUND";
        return false;
    }

    unsigned long* lens = res.fetchLengths();
    auto col = [&](int idx) -> std::string {
        if (!row[idx]) return "";
        return std::string(row[idx], lens ? lens[idx] : std::strlen(row[idx]));
    };

    const std::string groupName = col(1);
    const std::string avatar = col(2);
    const std::string avatarPath = col(3);
    const std::string description = col(5);
    const uint64_t ownerUserId = row[4] ? static_cast<uint64_t>(std::strtoull(row[4], nullptr, 10)) : 0;
    const uint64_t createdAt = row[6] ? static_cast<uint64_t>(std::strtoull(row[6], nullptr, 10)) : 0;
    const uint32_t memberCount = row[7] ? static_cast<uint32_t>(std::strtoul(row[7], nullptr, 10)) : 0;
    const std::string avatarUrl = avatarPath.empty() ? avatar : avatarPath;

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"group_name", simple_json::str(groupName)},
        {"avatar", simple_json::str(avatar)},
        {"avatar_url", simple_json::str(avatarUrl)},
        {"member_count", simple_json::num(static_cast<int>(memberCount))},
        {"owner_user_id", simple_json::num(ownerUserId)},
        {"description", simple_json::str(description)},
        {"created_at", simple_json::num(createdAt)},
    });
    return true;
}
