#include "message_repository.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "mysql_connection.h"
#include "simple_json.h"
#include "transaction.h"

bool MessageRepository::queryUserByAccount(MYSQL* conn,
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

bool MessageRepository::queryUserById(MYSQL* conn,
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

bool MessageRepository::upsertConversationMember(MYSQL* conn,
                                                 uint64_t conversationId,
                                                 uint64_t userId) const {
    std::string sql = "INSERT INTO conversation_members(conversation_id, user_id, role) VALUES(";
    sql += std::to_string(conversationId);
    sql += ",";
    sql += std::to_string(userId);
    sql += ",1) ON DUPLICATE KEY UPDATE user_id=user_id";
    return mysql_query(conn, sql.c_str()) == 0;
}

bool MessageRepository::ensureDirectConversation(MYSQL* conn,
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
    if (row && row[0]) {
        conversationId = static_cast<uint64_t>(std::strtoull(row[0], nullptr, 10));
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
        if (!ensureDirectConversation(conn, userA, userB, conversationId)) return false;
    }

    return true;
}

bool MessageRepository::isConversationMember(MYSQL* conn,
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

bool MessageRepository::insertMessage(MYSQL* conn,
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
    if (row && row[0]) createdAt = static_cast<uint64_t>(std::strtoull(row[0], nullptr, 10));
    mysql_free_result(res);

    return true;
}

bool MessageRepository::queryConversationMembers(MYSQL* conn,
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
        if (!row[0]) continue;
        userIds.push_back(static_cast<uint64_t>(std::strtoull(row[0], nullptr, 10)));
    }

    mysql_free_result(res);
    return true;
}

bool MessageRepository::updateUnreadOnMessage(MYSQL* conn,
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

bool MessageRepository::fetchHistory(uint64_t userId,
                                     uint64_t conversationId,
                                     uint64_t beforeMessageId,
                                     int limit,
                                     std::string& outJson,
                                     std::string& reason) const {
    outJson.clear();
    reason.clear();

    if (limit <= 0) limit = 30;
    if (limit > 100) limit = 100;

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    bool isMember = false;
    if (!isConversationMember(conn.raw(), conversationId, userId, isMember) || !isMember) {
        reason = "NOT_IN_CONVERSATION";
        return false;
    }

    std::string sql =
        "SELECT m.id, m.sender_user_id, u.account, u.nickname, u.avatar, m.content, UNIX_TIMESTAMP(m.created_at) "
        "FROM messages m JOIN ";
    sql += cfg_.table;
    sql += " u ON u.id=m.sender_user_id "
           "WHERE m.conversation_id=?";
    if (beforeMessageId > 0) {
        sql += " AND m.id<?";
    }
    sql += " ORDER BY m.id DESC LIMIT ?";

    MYSQL_STMT* stmt = mysql_stmt_init(conn.raw());
    if (!stmt) {
        reason = "INTERNAL_ERROR";
        return false;
    }
    if (mysql_stmt_prepare(stmt, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        reason = conn.lastError();
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND param[3]{};
    unsigned long long conv = conversationId;
    unsigned long long before = beforeMessageId;
    int lim = limit;

    param[0].buffer_type = MYSQL_TYPE_LONGLONG;
    param[0].is_unsigned = true;
    param[0].buffer = &conv;

    int idx = 1;
    if (beforeMessageId > 0) {
        param[idx].buffer_type = MYSQL_TYPE_LONGLONG;
        param[idx].is_unsigned = true;
        param[idx].buffer = &before;
        ++idx;
    }
    param[idx].buffer_type = MYSQL_TYPE_LONG;
    param[idx].buffer = &lim;

    if (mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0) {
        reason = conn.lastError();
        mysql_stmt_close(stmt);
        return false;
    }

    struct RowData {
        uint64_t id = 0;
        uint64_t senderId = 0;
        uint64_t ts = 0;
        std::string senderAccount;
        std::string senderNick;
        std::string senderAvatar;
        std::string content;
    };

    std::vector<RowData> rows;
    unsigned long long idBuf = 0;
    unsigned long long senderBuf = 0;
    char accountBuf[256] = {0};
    char nickBuf[256] = {0};
    char avatarBuf[64] = {0};
    char contentBuf[4096] = {0};
    unsigned long long tsBuf = 0;
    unsigned long accountLen = 0;
    unsigned long nickLen = 0;
    unsigned long avatarLen = 0;
    unsigned long contentLen = 0;
    bool idNull = false;
    bool senderNull = false;
    bool accountNull = false;
    bool nickNull = false;
    bool avatarNull = false;
    bool contentNull = false;
    bool tsNull = false;

    MYSQL_BIND resultBind[7]{};
    resultBind[0].buffer_type = MYSQL_TYPE_LONGLONG;
    resultBind[0].is_unsigned = true;
    resultBind[0].buffer = &idBuf;
    resultBind[0].is_null = &idNull;

    resultBind[1].buffer_type = MYSQL_TYPE_LONGLONG;
    resultBind[1].is_unsigned = true;
    resultBind[1].buffer = &senderBuf;
    resultBind[1].is_null = &senderNull;

    resultBind[2].buffer_type = MYSQL_TYPE_STRING;
    resultBind[2].buffer = accountBuf;
    resultBind[2].buffer_length = sizeof(accountBuf);
    resultBind[2].length = &accountLen;
    resultBind[2].is_null = &accountNull;

    resultBind[3].buffer_type = MYSQL_TYPE_STRING;
    resultBind[3].buffer = nickBuf;
    resultBind[3].buffer_length = sizeof(nickBuf);
    resultBind[3].length = &nickLen;
    resultBind[3].is_null = &nickNull;

    resultBind[4].buffer_type = MYSQL_TYPE_STRING;
    resultBind[4].buffer = avatarBuf;
    resultBind[4].buffer_length = sizeof(avatarBuf);
    resultBind[4].length = &avatarLen;
    resultBind[4].is_null = &avatarNull;

    resultBind[5].buffer_type = MYSQL_TYPE_STRING;
    resultBind[5].buffer = contentBuf;
    resultBind[5].buffer_length = sizeof(contentBuf);
    resultBind[5].length = &contentLen;
    resultBind[5].is_null = &contentNull;

    resultBind[6].buffer_type = MYSQL_TYPE_LONGLONG;
    resultBind[6].is_unsigned = true;
    resultBind[6].buffer = &tsBuf;
    resultBind[6].is_null = &tsNull;

    if (mysql_stmt_bind_result(stmt, resultBind) != 0) {
        reason = conn.lastError();
        mysql_stmt_close(stmt);
        return false;
    }

    while (true) {
        const int frc = mysql_stmt_fetch(stmt);
        if (frc == MYSQL_NO_DATA) break;
        if (!(frc == 0 || frc == MYSQL_DATA_TRUNCATED)) {
            reason = conn.lastError();
            mysql_stmt_close(stmt);
            return false;
        }
        RowData d;
        d.id = static_cast<uint64_t>(idBuf);
        d.senderId = static_cast<uint64_t>(senderBuf);
        d.ts = static_cast<uint64_t>(tsBuf);
        d.senderAccount = accountNull ? "" : std::string(accountBuf, accountLen);
        d.senderNick = nickNull ? "" : std::string(nickBuf, nickLen);
        d.senderAvatar = avatarNull ? "#ffffff" : std::string(avatarBuf, avatarLen);
        d.content = contentNull ? "" : std::string(contentBuf, contentLen);
        rows.push_back(std::move(d));
    }
    mysql_stmt_close(stmt);

    std::reverse(rows.begin(), rows.end());

    std::vector<std::string> messageItems;
    messageItems.reserve(rows.size());
    for (const RowData& d : rows) {
        messageItems.push_back(simple_json::obj({
            {"message_id", simple_json::num(d.id)},
            {"sender_id", simple_json::num(d.senderId)},
            {"sender_user_id", simple_json::num(d.senderId)},
            {"sender_account", simple_json::str(d.senderAccount)},
            {"sender_nickname", simple_json::str(d.senderNick)},
            {"sender_avatar", simple_json::str(d.senderAvatar)},
            {"content", simple_json::str(d.content)},
            {"ts", simple_json::num(d.ts)},
        }));
    }

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"messages", simple_json::arr(messageItems)},
    });
    return true;
}

bool MessageRepository::sendDirectMessage(uint64_t senderUserId,
                                          const std::string& peerAccount,
                                          const std::string& content,
                                          ChatEventResult& result,
                                          std::string& reason) const {
    result = ChatEventResult{};
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    uint64_t peerUserId = 0;
    std::string peerNickname;
    std::string peerSignature;
    std::string peerAvatar;
    if (!queryUserByAccount(conn.raw(), peerAccount, peerUserId, peerNickname, peerSignature, peerAvatar) || peerUserId == 0) {
        reason = "PEER_NOT_FOUND";
        return false;
    }

    MysqlTransaction tx(conn.raw());
    if (!tx.begin()) {
        reason = "INTERNAL_ERROR";
        return false;
    }

    uint64_t conversationId = 0;
    if (!ensureDirectConversation(conn.raw(), senderUserId, peerUserId, conversationId)) {
        tx.rollback();
        reason = "DIRECT_CONVERSATION_FAIL";
        return false;
    }

    uint64_t messageId = 0;
    uint64_t ts = 0;
    if (!insertMessage(conn.raw(), conversationId, senderUserId, content, messageId, ts)) {
        tx.rollback();
        reason = "SAVE_MESSAGE_FAIL";
        return false;
    }

    std::vector<uint64_t> allMembers;
    if (!updateUnreadOnMessage(conn.raw(), conversationId, senderUserId, allMembers)) {
        tx.rollback();
        reason = "UPDATE_UNREAD_FAIL";
        return false;
    }

    std::string senderAccount;
    std::string senderNickname;
    std::string senderSignature;
    std::string senderAvatar;
    if (!queryUserById(conn.raw(), senderUserId, senderAccount, senderNickname, senderSignature, senderAvatar)) {
        tx.rollback();
        reason = "SENDER_NOT_FOUND";
        return false;
    }

    if (!tx.commit()) {
        tx.rollback();
        reason = "INTERNAL_ERROR";
        return false;
    }

    result.conversationId = conversationId;
    result.messageId = messageId;
    result.receiverUserIds = allMembers;
    result.eventJson = simple_json::obj({
        {"kind", simple_json::str("direct")},
        {"conversation_id", simple_json::num(conversationId)},
        {"message_id", simple_json::num(messageId)},
        {"sender_user_id", simple_json::num(senderUserId)},
        {"sender_id", simple_json::num(senderUserId)},
        {"sender_account", simple_json::str(senderAccount)},
        {"sender_nickname", simple_json::str(senderNickname)},
        {"sender_avatar", simple_json::str(senderAvatar.empty() ? "#ffffff" : senderAvatar)},
        {"peer_account", simple_json::str(peerAccount)},
        {"content", simple_json::str(content)},
        {"preview_text", simple_json::str(content)},
        {"ts", simple_json::num(ts)},
    });
    return true;
}

bool MessageRepository::sendGroupMessage(uint64_t senderUserId,
                                         uint64_t conversationId,
                                         const std::string& content,
                                         ChatEventResult& result,
                                         std::string& reason) const {
    result = ChatEventResult{};
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    bool isMember = false;
    if (!isConversationMember(conn.raw(), conversationId, senderUserId, isMember) || !isMember) {
        reason = "NOT_IN_GROUP";
        return false;
    }

    MysqlTransaction tx(conn.raw());
    if (!tx.begin()) {
        reason = "INTERNAL_ERROR";
        return false;
    }

    uint64_t messageId = 0;
    uint64_t ts = 0;
    if (!insertMessage(conn.raw(), conversationId, senderUserId, content, messageId, ts)) {
        tx.rollback();
        reason = "SAVE_MESSAGE_FAIL";
        return false;
    }

    std::vector<uint64_t> allMembers;
    if (!updateUnreadOnMessage(conn.raw(), conversationId, senderUserId, allMembers)) {
        tx.rollback();
        reason = "UPDATE_UNREAD_FAIL";
        return false;
    }

    std::string senderAccount;
    std::string senderNickname;
    std::string senderSignature;
    std::string senderAvatar;
    if (!queryUserById(conn.raw(), senderUserId, senderAccount, senderNickname, senderSignature, senderAvatar)) {
        tx.rollback();
        reason = "SENDER_NOT_FOUND";
        return false;
    }

    if (!tx.commit()) {
        tx.rollback();
        reason = "INTERNAL_ERROR";
        return false;
    }

    result.conversationId = conversationId;
    result.messageId = messageId;
    result.receiverUserIds = allMembers;
    result.eventJson = simple_json::obj({
        {"kind", simple_json::str("group")},
        {"conversation_id", simple_json::num(conversationId)},
        {"message_id", simple_json::num(messageId)},
        {"sender_user_id", simple_json::num(senderUserId)},
        {"sender_id", simple_json::num(senderUserId)},
        {"sender_account", simple_json::str(senderAccount)},
        {"sender_nickname", simple_json::str(senderNickname)},
        {"sender_avatar", simple_json::str(senderAvatar.empty() ? "#ffffff" : senderAvatar)},
        {"content", simple_json::str(content)},
        {"preview_text", simple_json::str((senderNickname.empty() ? std::string("未知用户") : senderNickname) + "：" + content)},
        {"ts", simple_json::num(ts)},
    });
    return true;
}
