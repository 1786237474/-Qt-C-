#include "user_repository.h"
#include "auth_repository.h"
#include "conversation_repository.h"
#include "message_repository.h"
#include "logger.h"
#include "simple_json.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <set>
#include <sstream>
#include <vector>

namespace {

bool parse_uint64(const char* s, uint64_t& out) {
    if (!s) return false;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(s, &end, 10);
    if (end == s || *end != '\0') return false;
    out = static_cast<uint64_t>(v);
    return true;
}

bool parse_uint32(const char* s, uint32_t& out) {
    uint64_t tmp = 0;
    if (!parse_uint64(s, tmp)) return false;
    out = static_cast<uint32_t>(tmp);
    return true;
}

bool parse_uint64_or_zero(const char* s, uint64_t& out) {
    if (!s) {
        out = 0;
        return true;
    }
    return parse_uint64(s, out);
}

bool querySingleExists(MYSQL* conn, const std::string& sql, bool& exists) {
    exists = false;
    if (mysql_query(conn, sql.c_str()) != 0) return false;
    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;
    exists = (mysql_num_rows(res) > 0);
    mysql_free_result(res);
    return true;
}

bool columnExists(MYSQL* conn, const char* table, const char* column, bool& exists) {
    std::string escTable;
    escTable.resize(std::strlen(table) * 2 + 1);
    unsigned long tableLen = mysql_real_escape_string(
        conn,
        escTable.data(),
        table,
        static_cast<unsigned long>(std::strlen(table)));
    escTable.resize(tableLen);

    std::string escColumn;
    escColumn.resize(std::strlen(column) * 2 + 1);
    unsigned long colLen = mysql_real_escape_string(
        conn,
        escColumn.data(),
        column,
        static_cast<unsigned long>(std::strlen(column)));
    escColumn.resize(colLen);

    std::string sql =
        "SELECT 1 FROM information_schema.COLUMNS "
        "WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME='" +
        escTable + "' AND COLUMN_NAME='" + escColumn + "' LIMIT 1";

    return querySingleExists(conn, sql, exists);
}

bool ensureColumn(MYSQL* conn,
                  const char* table,
                  const char* column,
                  const char* alterSql,
                  std::string& reason) {
    bool exists = false;
    if (!columnExists(conn, table, column, exists)) {
        reason = mysql_error(conn);
        return false;
    }
    if (exists) return true;

    if (mysql_query(conn, alterSql) != 0) {
        reason = mysql_error(conn);
        return false;
    }
    return true;
}

}  // namespace

UserRepository::UserRepository() : cfg_(MysqlConfig{}) {}

UserRepository::UserRepository(MysqlConfig cfg) : cfg_(cfg) {}

MYSQL* UserRepository::openMysql() const {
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

bool UserRepository::escapeMysql(MYSQL* conn, const std::string& in, std::string& out) const {
    out.resize(in.size() * 2 + 1);
    const unsigned long n = mysql_real_escape_string(
        conn,
        out.data(),
        in.c_str(),
        static_cast<unsigned long>(in.size()));
    out.resize(n);
    return true;
}

bool UserRepository::beginTransaction(MYSQL* conn) const {
    const bool ok = mysql_autocommit(conn, 0) == 0;
    if (!ok) {
        Logger::error(std::string("begin transaction failed: ") + mysql_error(conn));
    }
    return ok;
}

bool UserRepository::commitTransaction(MYSQL* conn) const {
    if (mysql_commit(conn) != 0) {
        Logger::error(std::string("commit transaction failed: ") + mysql_error(conn));
        mysql_autocommit(conn, 1);
        return false;
    }
    const bool ok = mysql_autocommit(conn, 1) == 0;
    if (!ok) {
        Logger::error(std::string("restore autocommit failed: ") + mysql_error(conn));
    }
    return ok;
}

bool UserRepository::rollbackTransaction(MYSQL* conn) const {
    Logger::warn("transaction rollback");
    bool ok = true;
    if (mysql_rollback(conn) != 0) {
        Logger::error(std::string("rollback failed: ") + mysql_error(conn));
        ok = false;
    }
    if (mysql_autocommit(conn, 1) != 0) {
        Logger::error(std::string("restore autocommit after rollback failed: ") + mysql_error(conn));
        ok = false;
    }
    return ok;
}

std::string UserRepository::jsonEscape(const std::string& s) {
    return simple_json::escape(s);
}

std::string UserRepository::splitJoinJsonArray(const std::vector<std::string>& items) {
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += ",";
        out += "\"" + jsonEscape(items[i]) + "\"";
    }
    out += "]";
    return out;
}

bool UserRepository::splitTwo(const std::string& payload, char sep, std::string& left, std::string& right) {
    const size_t p = payload.find(sep);
    if (p == std::string::npos) return false;
    left = payload.substr(0, p);
    right = payload.substr(p + 1);
    return true;
}

bool UserRepository::initSchema(std::string& reason) const {
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    const char* sqls[] = {
        "CREATE TABLE IF NOT EXISTS users ("
        "id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,"
        "account VARCHAR(64) NOT NULL UNIQUE,"
        "password_hash VARCHAR(255) NOT NULL,"
        "nickname VARCHAR(64) NOT NULL,"
        "signature VARCHAR(255) NOT NULL DEFAULT '',"
        "avatar VARCHAR(16) NOT NULL DEFAULT '#ffffff',"
        "created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS friendships ("
        "user_id BIGINT UNSIGNED NOT NULL,"
        "friend_id BIGINT UNSIGNED NOT NULL,"
        "created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "PRIMARY KEY(user_id, friend_id),"
        "KEY idx_friend(friend_id)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS conversations ("
        "id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,"
        "type TINYINT UNSIGNED NOT NULL COMMENT '1 direct,2 group',"
        "title VARCHAR(128) NOT NULL DEFAULT '',"
        "avatar VARCHAR(16) NOT NULL DEFAULT '#ffffff',"
        "created_by BIGINT UNSIGNED NOT NULL DEFAULT 0,"
        "last_message_id BIGINT UNSIGNED NOT NULL DEFAULT 0,"
        "created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "updated_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,"
        "KEY idx_type(type),"
        "KEY idx_updated(updated_at),"
        "KEY idx_id_last_message(id, last_message_id),"
        "KEY idx_last_message(last_message_id)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS conversation_members ("
        "conversation_id BIGINT UNSIGNED NOT NULL,"
        "user_id BIGINT UNSIGNED NOT NULL,"
        "role TINYINT UNSIGNED NOT NULL DEFAULT 1 COMMENT '1 member,2 owner',"
        "unread_count INT UNSIGNED NOT NULL DEFAULT 0,"
        "last_read_message_id BIGINT UNSIGNED NOT NULL DEFAULT 0,"
        "joined_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "PRIMARY KEY(conversation_id, user_id),"
        "KEY idx_user(user_id),"
        "KEY idx_user_conversation(user_id, conversation_id),"
        "KEY idx_user_unread(user_id, unread_count)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS direct_conversations ("
        "user_low BIGINT UNSIGNED NOT NULL,"
        "user_high BIGINT UNSIGNED NOT NULL,"
        "conversation_id BIGINT UNSIGNED NOT NULL UNIQUE,"
        "PRIMARY KEY(user_low, user_high)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS messages ("
        "id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,"
        "conversation_id BIGINT UNSIGNED NOT NULL,"
        "sender_user_id BIGINT UNSIGNED NOT NULL,"
        "content TEXT NOT NULL,"
        "created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "KEY idx_conversation_id(conversation_id, id),"
        "KEY idx_sender(sender_user_id)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4"
    };

    for (const char* sql : sqls) {
        if (mysql_query(conn, sql) != 0) {
            reason = mysql_error(conn);
            mysql_close(conn);
            return false;
        }
    }

    struct AlterOp {
        const char* table;
        const char* column;
        const char* sql;
    };

    const AlterOp alters[] = {
        {"users", "avatar_path", "ALTER TABLE users ADD COLUMN avatar_path VARCHAR(255) NOT NULL DEFAULT '' AFTER avatar"},
        {"users", "gender", "ALTER TABLE users ADD COLUMN gender TINYINT UNSIGNED NOT NULL DEFAULT 0 AFTER avatar_path"},
        {"users", "birthday", "ALTER TABLE users ADD COLUMN birthday DATE NULL AFTER gender"},
        {"users", "country", "ALTER TABLE users ADD COLUMN country VARCHAR(64) NOT NULL DEFAULT '' AFTER birthday"},
        {"users", "province", "ALTER TABLE users ADD COLUMN province VARCHAR(64) NOT NULL DEFAULT '' AFTER country"},
        {"users", "city", "ALTER TABLE users ADD COLUMN city VARCHAR(64) NOT NULL DEFAULT '' AFTER province"},
        {"users", "updated_at", "ALTER TABLE users ADD COLUMN updated_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP AFTER created_at"},
        {"conversations", "avatar_path", "ALTER TABLE conversations ADD COLUMN avatar_path VARCHAR(255) NOT NULL DEFAULT '' AFTER avatar"},
        {"conversations", "description", "ALTER TABLE conversations ADD COLUMN description VARCHAR(255) NOT NULL DEFAULT '' AFTER avatar_path"},
    };

    for (const auto& op : alters) {
        if (!ensureColumn(conn, op.table, op.column, op.sql, reason)) {
            mysql_close(conn);
            return false;
        }
    }

    mysql_close(conn);
    return true;
}


bool UserRepository::queryUserByAccount(MYSQL* conn,
                                        const std::string& account,
                                        uint64_t& userId,
                                        std::string& nickname,
                                        std::string& signature,
                                        std::string& avatar) const {
    userId = 0;
    nickname.clear();
    signature.clear();
    avatar.clear();

    std::string sql = "SELECT id, nickname, signature, avatar FROM ";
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
    char nickBuf[256] = {0};
    char signBuf[1024] = {0};
    char avatarBuf[64] = {0};
    unsigned long nickLen = 0;
    unsigned long signLen = 0;
    unsigned long avatarLen = 0;
    bool idNull = false;
    bool nickNull = false;
    bool signNull = false;
    bool avatarNull = false;

    MYSQL_BIND result[4]{};
    result[0].buffer_type = MYSQL_TYPE_LONGLONG;
    result[0].is_unsigned = true;
    result[0].buffer = &idBuf;
    result[0].is_null = &idNull;

    result[1].buffer_type = MYSQL_TYPE_STRING;
    result[1].buffer = nickBuf;
    result[1].buffer_length = sizeof(nickBuf);
    result[1].length = &nickLen;
    result[1].is_null = &nickNull;

    result[2].buffer_type = MYSQL_TYPE_STRING;
    result[2].buffer = signBuf;
    result[2].buffer_length = sizeof(signBuf);
    result[2].length = &signLen;
    result[2].is_null = &signNull;

    result[3].buffer_type = MYSQL_TYPE_STRING;
    result[3].buffer = avatarBuf;
    result[3].buffer_length = sizeof(avatarBuf);
    result[3].length = &avatarLen;
    result[3].is_null = &avatarNull;

    if (mysql_stmt_bind_result(stmt, result) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    const int fetchRc = mysql_stmt_fetch(stmt);
    if (fetchRc == 0 || fetchRc == MYSQL_DATA_TRUNCATED) {
        userId = static_cast<uint64_t>(idBuf);
        if (!nickNull) nickname.assign(nickBuf, nickLen);
        if (!signNull) signature.assign(signBuf, signLen);
        if (!avatarNull) avatar.assign(avatarBuf, avatarLen);
    }

    mysql_stmt_close(stmt);
    return userId != 0;
}

bool UserRepository::queryUserById(MYSQL* conn,
                                   uint64_t userId,
                                   std::string& account,
                                   std::string& nickname,
                                   std::string& signature,
                                   std::string& avatar) const {
    account.clear();
    nickname.clear();
    signature.clear();
    avatar.clear();

    std::string sql = "SELECT account, nickname, signature, avatar FROM ";
    sql += cfg_.table;
    sql += " WHERE id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    MYSQL_ROW row = mysql_fetch_row(res);
    unsigned long* lens = mysql_fetch_lengths(res);
    if (row) {
        if (row[0]) account.assign(row[0], lens ? lens[0] : std::strlen(row[0]));
        if (row[1]) nickname.assign(row[1], lens ? lens[1] : std::strlen(row[1]));
        if (row[2]) signature.assign(row[2], lens ? lens[2] : std::strlen(row[2]));
        if (row[3]) avatar.assign(row[3], lens ? lens[3] : std::strlen(row[3]));
    }

    mysql_free_result(res);
    return !account.empty();
}

bool UserRepository::ensureDirectConversation(MYSQL* conn,
                                              uint64_t userA,
                                              uint64_t userB,
                                              uint64_t& conversationId) const {
    conversationId = 0;

    const uint64_t low = std::min(userA, userB);
    const uint64_t high = std::max(userA, userB);

    std::string q = "SELECT conversation_id FROM direct_conversations WHERE user_low=";
    q += std::to_string(low);
    q += " AND user_high=";
    q += std::to_string(high);
    q += " LIMIT 1";

    if (mysql_query(conn, q.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        parse_uint64_or_zero(row[0], conversationId);
    }
    mysql_free_result(res);

    if (conversationId != 0) {
        return true;
    }

    std::string ins = "INSERT INTO conversations(type, title, avatar, created_by) VALUES(1, '', '#ffffff', ";
    ins += std::to_string(userA);
    ins += ")";
    if (mysql_query(conn, ins.c_str()) != 0) return false;

    conversationId = static_cast<uint64_t>(mysql_insert_id(conn));
    if (conversationId == 0) return false;

    if (!upsertConversationMember(conn, conversationId, userA)) return false;
    if (!upsertConversationMember(conn, conversationId, userB)) return false;

    std::string mapSql = "INSERT INTO direct_conversations(user_low, user_high, conversation_id) VALUES(";
    mapSql += std::to_string(low);
    mapSql += ",";
    mapSql += std::to_string(high);
    mapSql += ",";
    mapSql += std::to_string(conversationId);
    mapSql += ")";

    if (mysql_query(conn, mapSql.c_str()) != 0) {
        // 并发下可能已被别的连接创建，回查一次。
        if (!ensureDirectConversation(conn, userA, userB, conversationId)) return false;
    }

    return true;
}

bool UserRepository::isConversationMember(MYSQL* conn,
                                          uint64_t conversationId,
                                          uint64_t userId,
                                          bool& isMember) const {
    isMember = false;

    std::string sql = "SELECT 1 FROM conversation_members WHERE conversation_id=";
    sql += std::to_string(conversationId);
    sql += " AND user_id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;
    isMember = (mysql_num_rows(res) > 0);
    mysql_free_result(res);
    return true;
}

bool UserRepository::queryConversationRole(MYSQL* conn,
                                           uint64_t conversationId,
                                           uint64_t userId,
                                           int& role) const {
    role = 0;

    std::string sql = "SELECT role FROM conversation_members WHERE conversation_id=";
    sql += std::to_string(conversationId);
    sql += " AND user_id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    MYSQL_ROW row = mysql_fetch_row(res);
    if (row && row[0]) {
        role = std::atoi(row[0]);
    }

    mysql_free_result(res);
    return role > 0;
}

bool UserRepository::upsertConversationMember(MYSQL* conn,
                                              uint64_t conversationId,
                                              uint64_t userId) const {
    std::string sql = "INSERT INTO conversation_members(conversation_id, user_id, role) VALUES(";
    sql += std::to_string(conversationId);
    sql += ",";
    sql += std::to_string(userId);
    sql += ",1) ON DUPLICATE KEY UPDATE user_id=user_id";
    return mysql_query(conn, sql.c_str()) == 0;
}

bool UserRepository::insertMessage(MYSQL* conn,
                                   uint64_t conversationId,
                                   uint64_t senderUserId,
                                   const std::string& content,
                                   uint64_t& messageId,
                                   uint64_t& createdAt) const {
    messageId = 0;
    createdAt = 0;

    const std::string sql = "INSERT INTO messages(conversation_id, sender_user_id, content) VALUES(?,?,?)";
    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (!stmt) return false;
    if (mysql_stmt_prepare(stmt, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND bind[3]{};
    unsigned long long conv = conversationId;
    unsigned long long sender = senderUserId;
    unsigned long contentLen = static_cast<unsigned long>(content.size());

    bind[0].buffer_type = MYSQL_TYPE_LONGLONG;
    bind[0].is_unsigned = true;
    bind[0].buffer = &conv;

    bind[1].buffer_type = MYSQL_TYPE_LONGLONG;
    bind[1].is_unsigned = true;
    bind[1].buffer = &sender;

    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = const_cast<char*>(content.c_str());
    bind[2].buffer_length = contentLen;
    bind[2].length = &contentLen;

    if (mysql_stmt_bind_param(stmt, bind) != 0 || mysql_stmt_execute(stmt) != 0) {
        mysql_stmt_close(stmt);
        return false;
    }
    mysql_stmt_close(stmt);

    messageId = static_cast<uint64_t>(mysql_insert_id(conn));

    std::string upd = "UPDATE conversations SET last_message_id=";
    upd += std::to_string(messageId);
    upd += " WHERE id=";
    upd += std::to_string(conversationId);
    if (mysql_query(conn, upd.c_str()) != 0) return false;

    std::string q = "SELECT UNIX_TIMESTAMP(created_at) FROM messages WHERE id=";
    q += std::to_string(messageId);
    q += " LIMIT 1";
    if (mysql_query(conn, q.c_str()) != 0) return false;
    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) parse_uint64_or_zero(row[0], createdAt);
    mysql_free_result(res);

    return true;
}

bool UserRepository::queryConversationMembers(MYSQL* conn,
                                              uint64_t conversationId,
                                              std::vector<uint64_t>& userIds) const {
    userIds.clear();

    std::string sql = "SELECT user_id FROM conversation_members WHERE conversation_id=";
    sql += std::to_string(conversationId);

    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        uint64_t uid = 0;
        if (parse_uint64_or_zero(row[0], uid) && uid != 0) {
            userIds.push_back(uid);
        }
    }

    mysql_free_result(res);
    return true;
}

bool UserRepository::updateUnreadOnMessage(MYSQL* conn,
                                           uint64_t conversationId,
                                           uint64_t senderUserId,
                                           std::vector<uint64_t>& receivers) const {
    if (!queryConversationMembers(conn, conversationId, receivers)) return false;

    std::string upd = "UPDATE conversation_members SET unread_count = unread_count + 1 WHERE conversation_id=";
    upd += std::to_string(conversationId);
    upd += " AND user_id<>";
    upd += std::to_string(senderUserId);

    if (mysql_query(conn, upd.c_str()) != 0) return false;

    std::string clearSender = "UPDATE conversation_members SET unread_count=0 WHERE conversation_id=";
    clearSender += std::to_string(conversationId);
    clearSender += " AND user_id=";
    clearSender += std::to_string(senderUserId);
    if (mysql_query(conn, clearSender.c_str()) != 0) return false;

    return true;
}

bool UserRepository::registerUser(const std::string& account,
                                  const std::string& password,
                                  const std::string& nickname,
                                  std::string& reason) const {
    AuthRepository authRepo(cfg_);
    return authRepo.registerUser(account, password, nickname, reason);
}

bool UserRepository::login(const std::string& account,
                           const std::string& password,
                           uint64_t& userId,
                           LoginProfile& profile,
                           std::string& reason) const {
    AuthRepository authRepo(cfg_);
    return authRepo.login(account, password, userId, profile, reason);
}

bool UserRepository::fetchBootstrap(uint64_t userId,
                                    std::string& outJson,
                                    std::string& reason) const {
    ConversationRepository conversationRepo(cfg_);
    return conversationRepo.fetchBootstrap(userId, outJson, reason);
}

bool UserRepository::fetchHistory(uint64_t userId,
                                  uint64_t conversationId,
                                  uint64_t beforeMessageId,
                                  int limit,
                                  std::string& outJson,
                                  std::string& reason) const {
    MessageRepository messageRepo(cfg_);
    return messageRepo.fetchHistory(userId, conversationId, beforeMessageId, limit, outJson, reason);
}

bool UserRepository::addFriendByAccount(uint64_t userId,
                                        const std::string& friendAccount,
                                        std::string& outJson,
                                        std::string& reason) const {
    outJson.clear();
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    uint64_t friendId = 0;
    std::string fn;
    std::string fs;
    std::string fv;
    if (!queryUserByAccount(conn, friendAccount, friendId, fn, fs, fv)) {
        mysql_close(conn);
        reason = "FRIEND_NOT_FOUND";
        return false;
    }

    if (friendId == userId) {
        mysql_close(conn);
        reason = "CANNOT_ADD_SELF";
        return false;
    }

    if (!beginTransaction(conn)) {
        mysql_close(conn);
        reason = "INTERNAL_ERROR";
        return false;
    }

    std::string insA = "INSERT IGNORE INTO friendships(user_id, friend_id) VALUES(" +
                       std::to_string(userId) + "," + std::to_string(friendId) + ")";
    std::string insB = "INSERT IGNORE INTO friendships(user_id, friend_id) VALUES(" +
                       std::to_string(friendId) + "," + std::to_string(userId) + ")";

    if (mysql_query(conn, insA.c_str()) != 0 || mysql_query(conn, insB.c_str()) != 0) {
        rollbackTransaction(conn);
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    uint64_t conversationId = 0;
    if (!ensureDirectConversation(conn, userId, friendId, conversationId)) {
        rollbackTransaction(conn);
        reason = "DIRECT_CONVERSATION_FAIL";
        mysql_close(conn);
        return false;
    }

    if (!commitTransaction(conn)) {
        rollbackTransaction(conn);
        reason = "INTERNAL_ERROR";
        mysql_close(conn);
        return false;
    }

    outJson = simple_json::obj({
        {"friend_user_id", simple_json::num(friendId)},
        {"friend_account", simple_json::str(friendAccount)},
        {"friend_nickname", simple_json::str(fn)},
        {"friend_avatar", simple_json::str(fv.empty() ? "#ffffff" : fv)},
        {"conversation_id", simple_json::num(conversationId)},
    });

    mysql_close(conn);
    return true;
}

bool UserRepository::createGroup(uint64_t ownerUserId,
                                 const std::string& groupName,
                                 const std::vector<std::string>& memberAccounts,
                                 std::string& outJson,
                                 std::string& reason,
                                 std::vector<uint64_t>* affectedUserIds) const {
    outJson.clear();
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    if (!beginTransaction(conn)) {
        mysql_close(conn);
        reason = "INTERNAL_ERROR";
        return false;
    }

    const std::string sql = "INSERT INTO conversations(type, title, avatar, created_by) VALUES(2, ?, '#80cbc4', ?)";
    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (!stmt) {
        rollbackTransaction(conn);
        reason = "INTERNAL_ERROR";
        mysql_close(conn);
        return false;
    }
    if (mysql_stmt_prepare(stmt, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        mysql_stmt_close(stmt);
        rollbackTransaction(conn);
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    MYSQL_BIND bind[2]{};
    unsigned long titleLen = static_cast<unsigned long>(groupName.size());
    unsigned long long owner = ownerUserId;

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(groupName.c_str());
    bind[0].buffer_length = titleLen;
    bind[0].length = &titleLen;

    bind[1].buffer_type = MYSQL_TYPE_LONGLONG;
    bind[1].is_unsigned = true;
    bind[1].buffer = &owner;

    if (mysql_stmt_bind_param(stmt, bind) != 0 || mysql_stmt_execute(stmt) != 0) {
        mysql_stmt_close(stmt);
        rollbackTransaction(conn);
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }
    mysql_stmt_close(stmt);

    const uint64_t conversationId = static_cast<uint64_t>(mysql_insert_id(conn));
    if (!upsertConversationMember(conn, conversationId, ownerUserId)) {
        rollbackTransaction(conn);
        reason = "ADD_OWNER_FAIL";
        mysql_close(conn);
        return false;
    }

    std::set<uint64_t> added;
    added.insert(ownerUserId);
    std::vector<std::string> addedAccounts;
    std::vector<std::string> addedMembers;
    if (affectedUserIds) {
        affectedUserIds->clear();
        affectedUserIds->push_back(ownerUserId);
    }

    for (const std::string& acc : memberAccounts) {
        uint64_t uid = 0;
        std::string n;
        std::string s;
        std::string a;
        if (!queryUserByAccount(conn, acc, uid, n, s, a)) {
            continue;
        }
        if (added.count(uid) > 0) {
            continue;
        }
        if (!upsertConversationMember(conn, conversationId, uid)) {
            continue;
        }
        added.insert(uid);
        addedAccounts.push_back(acc);
        addedMembers.push_back(simple_json::obj({
            {"user_id", simple_json::num(uid)},
            {"account", simple_json::str(acc)},
            {"nickname", simple_json::str(n.empty() ? acc : n)},
            {"avatar", simple_json::str(a.empty() ? "#ffffff" : a)},
        }));
        if (affectedUserIds) {
            affectedUserIds->push_back(uid);
        }
    }

    std::string ownerRole = "UPDATE conversation_members SET role=3 WHERE conversation_id=" +
                            std::to_string(conversationId) + " AND user_id=" + std::to_string(ownerUserId);
    if (mysql_query(conn, ownerRole.c_str()) != 0) {
        rollbackTransaction(conn);
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    if (!commitTransaction(conn)) {
        rollbackTransaction(conn);
        reason = "INTERNAL_ERROR";
        mysql_close(conn);
        return false;
    }

    std::vector<std::string> addedJson;
    addedJson.reserve(addedAccounts.size());
    for (const std::string& acc : addedAccounts) {
        addedJson.push_back(simple_json::str(acc));
    }
    std::vector<std::string> addedUserJson;
    if (affectedUserIds) {
        addedUserJson.reserve(affectedUserIds->size());
        for (uint64_t uid : *affectedUserIds) {
            addedUserJson.push_back(simple_json::num(uid));
        }
    }
    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"group_name", simple_json::str(groupName)},
        {"added_accounts", simple_json::arr(addedJson)},
        {"added_user_ids", simple_json::arr(addedUserJson)},
        {"added_members", simple_json::arr(addedMembers)},
        {"event_ts", simple_json::num(static_cast<uint64_t>(std::time(nullptr)))},
    });

    mysql_close(conn);
    return true;
}

bool UserRepository::inviteGroupMembers(uint64_t operatorUserId,
                                        uint64_t conversationId,
                                        const std::vector<std::string>& memberAccounts,
                                        std::string& outJson,
                                        std::string& reason,
                                        std::vector<uint64_t>* affectedUserIds) const {
    outJson.clear();
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    bool isMember = false;
    if (!isConversationMember(conn, conversationId, operatorUserId, isMember) || !isMember) {
        mysql_close(conn);
        reason = "NOT_IN_GROUP";
        return false;
    }

    if (!beginTransaction(conn)) {
        mysql_close(conn);
        reason = "INTERNAL_ERROR";
        return false;
    }

    int role = 0;
    if (!queryConversationRole(conn, conversationId, operatorUserId, role) || role < static_cast<int>(GroupRole::ADMIN)) {
        mysql_close(conn);
        reason = "PERMISSION_DENIED";
        return false;
    }

    std::vector<std::string> addedAccounts;
    std::vector<std::string> addedMembers;
    if (affectedUserIds) {
        affectedUserIds->clear();
    }
    for (const std::string& acc : memberAccounts) {
        uint64_t uid = 0;
        std::string n;
        std::string s;
        std::string a;
        if (!queryUserByAccount(conn, acc, uid, n, s, a) || uid == 0) {
            continue;
        }

        if (upsertConversationMember(conn, conversationId, uid)) {
            addedAccounts.push_back(acc);
            addedMembers.push_back(simple_json::obj({
                {"user_id", simple_json::num(uid)},
                {"account", simple_json::str(acc)},
                {"nickname", simple_json::str(n.empty() ? acc : n)},
                {"avatar", simple_json::str(a.empty() ? "#ffffff" : a)},
            }));
            if (affectedUserIds) {
                affectedUserIds->push_back(uid);
            }
        }
    }

    if (!commitTransaction(conn)) {
        rollbackTransaction(conn);
        reason = "INTERNAL_ERROR";
        mysql_close(conn);
        return false;
    }

    std::vector<std::string> addedJson;
    addedJson.reserve(addedAccounts.size());
    for (const std::string& acc : addedAccounts) {
        addedJson.push_back(simple_json::str(acc));
    }
    std::vector<std::string> addedUserJson;
    if (affectedUserIds) {
        addedUserJson.reserve(affectedUserIds->size());
        for (uint64_t uid : *affectedUserIds) {
            addedUserJson.push_back(simple_json::num(uid));
        }
    }
    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"added_accounts", simple_json::arr(addedJson)},
        {"added_user_ids", simple_json::arr(addedUserJson)},
        {"added_members", simple_json::arr(addedMembers)},
        {"event_ts", simple_json::num(static_cast<uint64_t>(std::time(nullptr)))},
    });

    mysql_close(conn);
    return true;
}

bool UserRepository::markConversationRead(uint64_t userId,
                                          uint64_t conversationId,
                                          std::string& outJson,
                                          std::string& reason) const {
    outJson.clear();
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    bool isMember = false;
    if (!isConversationMember(conn, conversationId, userId, isMember) || !isMember) {
        mysql_close(conn);
        reason = "NOT_IN_CONVERSATION";
        return false;
    }

    if (!beginTransaction(conn)) {
        mysql_close(conn);
        reason = "INTERNAL_ERROR";
        return false;
    }

    std::string sql =
        "UPDATE conversation_members cm "
        "JOIN conversations c ON c.id=cm.conversation_id "
        "SET cm.unread_count=0, cm.last_read_message_id=c.last_message_id "
        "WHERE cm.conversation_id=" + std::to_string(conversationId) +
        " AND cm.user_id=" + std::to_string(userId);

    if (mysql_query(conn, sql.c_str()) != 0) {
        rollbackTransaction(conn);
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    if (!commitTransaction(conn)) {
        rollbackTransaction(conn);
        reason = "INTERNAL_ERROR";
        mysql_close(conn);
        return false;
    }

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"unread", simple_json::num(0)},
    });

    mysql_close(conn);
    return true;
}

bool UserRepository::sendDirectMessage(uint64_t senderUserId,
                                       const std::string& peerAccount,
                                       const std::string& content,
                                       ChatEventResult& result,
                                       std::string& reason) const {
    MessageRepository messageRepo(cfg_);
    return messageRepo.sendDirectMessage(senderUserId, peerAccount, content, result, reason);
}

bool UserRepository::sendGroupMessage(uint64_t senderUserId,
                                      uint64_t conversationId,
                                      const std::string& content,
                                      ChatEventResult& result,
                                      std::string& reason) const {
    MessageRepository messageRepo(cfg_);
    return messageRepo.sendGroupMessage(senderUserId, conversationId, content, result, reason);
}

bool UserRepository::queryConversationUnread(uint64_t userId,
                                             uint64_t conversationId,
                                             uint32_t& unread,
                                             std::string& reason) const {
    reason.clear();
    unread = 0;

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::string sql = "SELECT unread_count FROM conversation_members WHERE conversation_id=";
    sql += std::to_string(conversationId);
    sql += " AND user_id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

    if (mysql_query(conn, sql.c_str()) != 0) {
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) {
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    MYSQL_ROW row = mysql_fetch_row(res);
    if (!row || !parse_uint32(row[0], unread)) {
        mysql_free_result(res);
        mysql_close(conn);
        reason = "NOT_IN_CONVERSATION";
        return false;
    }

    mysql_free_result(res);
    mysql_close(conn);
    return true;
}

bool UserRepository::queryFriendIds(uint64_t userId,
                                    std::vector<uint64_t>& friendIds,
                                    std::string& reason) const {
    reason.clear();
    friendIds.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::string sql = "SELECT friend_id FROM friendships WHERE user_id=" + std::to_string(userId);
    if (mysql_query(conn, sql.c_str()) != 0) {
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) {
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        uint64_t fid = 0;
        if (parse_uint64_or_zero(row[0], fid) && fid != 0) {
            friendIds.push_back(fid);
        }
    }

    mysql_free_result(res);
    mysql_close(conn);
    return true;
}

bool UserRepository::renameGroupTitle(uint64_t operatorUserId,
                                      uint64_t conversationId,
                                      const std::string& newTitle,
                                      std::string& outJson,
                                      std::string& reason) const {
    outJson.clear();
    reason.clear();

    MYSQL* conn = openMysql();
    if (!conn) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    int role = 0;
    if (!queryConversationRole(conn, conversationId, operatorUserId, role) || role < static_cast<int>(GroupRole::ADMIN)) {
        mysql_close(conn);
        reason = "PERMISSION_DENIED";
        return false;
    }

    std::string esc;
    if (!escapeMysql(conn, newTitle, esc)) {
        mysql_close(conn);
        reason = "BAD_PAYLOAD";
        return false;
    }

    std::string sql = "UPDATE conversations SET title='";
    sql += esc;
    sql += "' WHERE id=";
    sql += std::to_string(conversationId);
    sql += " AND type=2";

    if (mysql_query(conn, sql.c_str()) != 0) {
        reason = mysql_error(conn);
        mysql_close(conn);
        return false;
    }

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"title", simple_json::str(newTitle)},
    });

    mysql_close(conn);
    return true;
}
