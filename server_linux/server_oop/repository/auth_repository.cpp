#include "auth_repository.h"

#include <sodium.h>

#include <cstdlib>
#include <cstring>

#include "logger.h"

AuthRepository::AuthRepository(UserRepository::MysqlConfig cfg) : cfg_(cfg) {}

MYSQL* AuthRepository::openMysql() const {
    MYSQL* conn = mysql_init(nullptr);
    if (!conn) return nullptr;

    mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    if (!mysql_real_connect(conn, cfg_.host, cfg_.user, cfg_.password, cfg_.db, cfg_.port, nullptr, 0)) {
        Logger::error(std::string("db connect failed: ") + mysql_error(conn));
        mysql_close(conn);
        return nullptr;
    }
    return conn;
}

bool AuthRepository::accountExists(MYSQL* conn, const std::string& account, bool& exists) const {
    exists = false;

    std::string escAccount;
    escAccount.resize(account.size() * 2 + 1);
    const unsigned long escLen = mysql_real_escape_string(
        conn,
        escAccount.data(),
        account.c_str(),
        static_cast<unsigned long>(account.size()));
    escAccount.resize(escLen);

    std::string sql = "SELECT 1 FROM ";
    sql += cfg_.table;
    sql += " WHERE account='";
    sql += escAccount;
    sql += "' LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    exists = (mysql_num_rows(res) > 0);
    mysql_free_result(res);
    return true;
}

bool AuthRepository::insertUser(MYSQL* conn,
                                const std::string& account,
                                const std::string& passwordHash,
                                const std::string& nickname) const {
    std::string sql = "INSERT INTO ";
    sql += cfg_.table;
    sql += "(account, password_hash, nickname) VALUES(?,?,?)";

    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (!stmt) return false;
    if (mysql_stmt_prepare(stmt, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND bind[3]{};
    unsigned long len0 = static_cast<unsigned long>(account.size());
    unsigned long len1 = static_cast<unsigned long>(passwordHash.size());
    unsigned long len2 = static_cast<unsigned long>(nickname.size());

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(account.c_str());
    bind[0].buffer_length = len0;
    bind[0].length = &len0;

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = const_cast<char*>(passwordHash.c_str());
    bind[1].buffer_length = len1;
    bind[1].length = &len1;

    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = const_cast<char*>(nickname.c_str());
    bind[2].buffer_length = len2;
    bind[2].length = &len2;

    const bool ok = (mysql_stmt_bind_param(stmt, bind) == 0 && mysql_stmt_execute(stmt) == 0);
    mysql_stmt_close(stmt);
    return ok;
}

bool AuthRepository::queryLoginUser(MYSQL* conn,
                                    const std::string& account,
                                    bool& exists,
                                    uint64_t& userId,
                                    std::string& passwordHash,
                                    std::string& accountOut,
                                    std::string& nickname,
                                    std::string& signature,
                                    std::string& avatar,
                                    std::string& avatarPath,
                                    unsigned& gender,
                                    std::string& birthday,
                                    std::string& country,
                                    std::string& province,
                                    std::string& city) const {
    exists = false;
    userId = 0;
    passwordHash.clear();
    accountOut.clear();
    nickname.clear();
    signature.clear();
    avatar.clear();
    avatarPath.clear();
    gender = 0;
    birthday.clear();
    country.clear();
    province.clear();
    city.clear();

    std::string sql =
        "SELECT id, account, password_hash, nickname, signature, avatar, avatar_path, gender, "
        "IFNULL(DATE_FORMAT(birthday, '%Y-%m-%d'), ''), country, province, city FROM ";
    sql += cfg_.table;
    sql += " WHERE account=? LIMIT 1";

    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (!stmt) return false;
    if (mysql_stmt_prepare(stmt, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND param[1]{};
    unsigned long accountLen = static_cast<unsigned long>(account.size());
    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = const_cast<char*>(account.c_str());
    param[0].buffer_length = accountLen;
    param[0].length = &accountLen;
    if (mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    unsigned long long idBuf = 0;
    char accountBuf[128] = {0};
    char hashBuf[512] = {0};
    char nickBuf[256] = {0};
    char signBuf[1024] = {0};
    char avatarBuf[256] = {0};
    char avatarPathBuf[512] = {0};
    unsigned int genderBuf = 0;
    char birthdayBuf[32] = {0};
    char countryBuf[128] = {0};
    char provinceBuf[128] = {0};
    char cityBuf[128] = {0};
    unsigned long accountOutLen = 0;
    unsigned long hashLen = 0;
    unsigned long nickLen = 0;
    unsigned long signLen = 0;
    unsigned long avatarLen = 0;
    unsigned long avatarPathLen = 0;
    unsigned long birthdayLen = 0;
    unsigned long countryLen = 0;
    unsigned long provinceLen = 0;
    unsigned long cityLen = 0;
    bool idNull = false;
    bool accountOutNull = false;
    bool hashNull = false;
    bool nickNull = false;
    bool signNull = false;
    bool avatarNull = false;
    bool avatarPathNull = false;
    bool genderNull = false;
    bool birthdayNull = false;
    bool countryNull = false;
    bool provinceNull = false;
    bool cityNull = false;

    MYSQL_BIND result[12]{};
    result[0].buffer_type = MYSQL_TYPE_LONGLONG;
    result[0].is_unsigned = true;
    result[0].buffer = &idBuf;
    result[0].is_null = &idNull;

    result[1].buffer_type = MYSQL_TYPE_STRING;
    result[1].buffer = accountBuf;
    result[1].buffer_length = sizeof(accountBuf);
    result[1].length = &accountOutLen;
    result[1].is_null = &accountOutNull;

    result[2].buffer_type = MYSQL_TYPE_STRING;
    result[2].buffer = hashBuf;
    result[2].buffer_length = sizeof(hashBuf);
    result[2].length = &hashLen;
    result[2].is_null = &hashNull;

    result[3].buffer_type = MYSQL_TYPE_STRING;
    result[3].buffer = nickBuf;
    result[3].buffer_length = sizeof(nickBuf);
    result[3].length = &nickLen;
    result[3].is_null = &nickNull;

    result[4].buffer_type = MYSQL_TYPE_STRING;
    result[4].buffer = signBuf;
    result[4].buffer_length = sizeof(signBuf);
    result[4].length = &signLen;
    result[4].is_null = &signNull;

    result[5].buffer_type = MYSQL_TYPE_STRING;
    result[5].buffer = avatarBuf;
    result[5].buffer_length = sizeof(avatarBuf);
    result[5].length = &avatarLen;
    result[5].is_null = &avatarNull;

    result[6].buffer_type = MYSQL_TYPE_STRING;
    result[6].buffer = avatarPathBuf;
    result[6].buffer_length = sizeof(avatarPathBuf);
    result[6].length = &avatarPathLen;
    result[6].is_null = &avatarPathNull;

    result[7].buffer_type = MYSQL_TYPE_LONG;
    result[7].is_unsigned = true;
    result[7].buffer = &genderBuf;
    result[7].is_null = &genderNull;

    result[8].buffer_type = MYSQL_TYPE_STRING;
    result[8].buffer = birthdayBuf;
    result[8].buffer_length = sizeof(birthdayBuf);
    result[8].length = &birthdayLen;
    result[8].is_null = &birthdayNull;

    result[9].buffer_type = MYSQL_TYPE_STRING;
    result[9].buffer = countryBuf;
    result[9].buffer_length = sizeof(countryBuf);
    result[9].length = &countryLen;
    result[9].is_null = &countryNull;

    result[10].buffer_type = MYSQL_TYPE_STRING;
    result[10].buffer = provinceBuf;
    result[10].buffer_length = sizeof(provinceBuf);
    result[10].length = &provinceLen;
    result[10].is_null = &provinceNull;

    result[11].buffer_type = MYSQL_TYPE_STRING;
    result[11].buffer = cityBuf;
    result[11].buffer_length = sizeof(cityBuf);
    result[11].length = &cityLen;
    result[11].is_null = &cityNull;

    if (mysql_stmt_bind_result(stmt, result) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    const int fetchRc = mysql_stmt_fetch(stmt);
    if (fetchRc == 0 || fetchRc == MYSQL_DATA_TRUNCATED) {
        exists = true;
        userId = static_cast<uint64_t>(idBuf);
        if (!accountOutNull) accountOut.assign(accountBuf, accountOutLen);
        if (!hashNull) passwordHash.assign(hashBuf, hashLen);
        if (!nickNull) nickname.assign(nickBuf, nickLen);
        if (!signNull) signature.assign(signBuf, signLen);
        if (!avatarNull) avatar.assign(avatarBuf, avatarLen);
        if (!avatarPathNull) avatarPath.assign(avatarPathBuf, avatarPathLen);
        if (!genderNull) gender = static_cast<unsigned>(genderBuf);
        if (!birthdayNull) birthday.assign(birthdayBuf, birthdayLen);
        if (!countryNull) country.assign(countryBuf, countryLen);
        if (!provinceNull) province.assign(provinceBuf, provinceLen);
        if (!cityNull) city.assign(cityBuf, cityLen);
    }

    mysql_stmt_close(stmt);
    return true;
}

bool AuthRepository::hashPasswordArgon2id(const std::string& plain, std::string& outHash) {
    char hashed[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(
            hashed,
            plain.c_str(),
            plain.size(),
            crypto_pwhash_OPSLIMIT_MODERATE,
            crypto_pwhash_MEMLIMIT_MODERATE) != 0) {
        return false;
    }
    outHash = hashed;
    return true;
}

bool AuthRepository::verifyPasswordArgon2id(const std::string& plain, const std::string& storedHash) {
    return crypto_pwhash_str_verify(storedHash.c_str(), plain.c_str(), plain.size()) == 0;
}

bool AuthRepository::registerUser(const std::string& account,
                                  const std::string& password,
                                  const std::string& nickname,
                                  std::string& reason) const {
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "REGISTER_FAIL";
        return false;
    }

    bool exists = false;
    if (!accountExists(conn, account, exists)) {
        mysql_close(conn);
        reason = "REGISTER_FAIL";
        return false;
    }
    if (exists) {
        mysql_close(conn);
        reason = "ACCOUNT_EXISTS";
        return false;
    }

    std::string passwordHash;
    if (!hashPasswordArgon2id(password, passwordHash)) {
        mysql_close(conn);
        reason = "REGISTER_FAIL";
        return false;
    }

    if (!insertUser(conn, account, passwordHash, nickname)) {
        mysql_close(conn);
        reason = "REGISTER_FAIL";
        return false;
    }

    mysql_close(conn);
    reason = "REGISTER_OK";
    return true;
}

bool AuthRepository::login(const std::string& account,
                           const std::string& password,
                           uint64_t& userId,
                           LoginProfile& profile,
                           std::string& reason) const {
    reason.clear();
    userId = 0;
    profile = LoginProfile{};

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    bool exists = false;
    std::string storedHash;
    std::string accountOut;
    std::string nickname;
    std::string signature;
    std::string avatar;
    std::string avatarPath;
    unsigned gender = 0;
    std::string birthday;
    std::string country;
    std::string province;
    std::string city;

    if (!queryLoginUser(conn,
                        account,
                        exists,
                        userId,
                        storedHash,
                        accountOut,
                        nickname,
                        signature,
                        avatar,
                        avatarPath,
                        gender,
                        birthday,
                        country,
                        province,
                        city)) {
        mysql_close(conn);
        reason = "INTERNAL_ERROR";
        return false;
    }

    if (!exists || userId == 0) {
        mysql_close(conn);
        reason = "ACCOUNT_NOT_FOUND";
        return false;
    }

    if (!verifyPasswordArgon2id(password, storedHash)) {
        mysql_close(conn);
        reason = "WRONG_PASSWORD";
        return false;
    }

    mysql_close(conn);

    profile.userId = userId;
    profile.account = accountOut.empty() ? account : accountOut;
    profile.nickname = nickname.empty() ? account : nickname;
    profile.signature = signature.empty() ? "个性签名：这个人很懒，暂未填写。" : signature;
    profile.avatar = avatar.empty() ? "#ffffff" : avatar;
    profile.avatarUrl = avatarPath.empty() ? profile.avatar : avatarPath;
    profile.gender = (gender == 1 ? "male" : (gender == 2 ? "female" : "unknown"));
    profile.birthday = birthday;
    profile.country = country;
    profile.province = province;
    profile.city = city;
    return true;
}
