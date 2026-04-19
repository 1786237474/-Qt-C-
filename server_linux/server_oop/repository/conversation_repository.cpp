#include "conversation_repository.h"

#include <cstdlib>
#include <cstring>

#include "mysql_connection.h"
#include "simple_json.h"
#include "transaction.h"

namespace {

bool parse_uint64_or_zero(const char* s, uint64_t& out) {
    if (!s) {
        out = 0;
        return true;
    }
    char* end = nullptr;
    const unsigned long long v = std::strtoull(s, &end, 10);
    if (end == s || *end != '\0') return false;
    out = static_cast<uint64_t>(v);
    return true;
}

bool parse_uint32_or_zero(const char* s, uint32_t& out) {
    uint64_t tmp = 0;
    if (!parse_uint64_or_zero(s, tmp)) return false;
    out = static_cast<uint32_t>(tmp);
    return true;
}

}  // namespace

bool ConversationRepository::queryUserById(MYSQL* conn,
                                           uint64_t userId,
                                           std::string& account,
                                           std::string& nickname,
                                           std::string& signature,
                                           std::string& avatar,
                                           std::string& avatarUrl,
                                           std::string& gender,
                                           std::string& birthday,
                                           std::string& country,
                                           std::string& province,
                                           std::string& city) const {
    account.clear();
    nickname.clear();
    signature.clear();
    avatar.clear();
    avatarUrl.clear();
    gender.clear();
    birthday.clear();
    country.clear();
    province.clear();
    city.clear();

    std::string sql =
        "SELECT account, nickname, signature, avatar, avatar_path, gender, "
        "IFNULL(DATE_FORMAT(birthday, '%Y-%m-%d'), ''), country, province, city FROM ";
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
        if (row[4]) avatarUrl.assign(row[4], lens ? lens[4] : std::strlen(row[4]));
        if (row[5]) {
            const unsigned g = static_cast<unsigned>(std::strtoul(row[5], nullptr, 10));
            gender = (g == 1 ? "male" : (g == 2 ? "female" : "unknown"));
        } else {
            gender = "unknown";
        }
        if (row[6]) birthday.assign(row[6], lens ? lens[6] : std::strlen(row[6]));
        if (row[7]) country.assign(row[7], lens ? lens[7] : std::strlen(row[7]));
        if (row[8]) province.assign(row[8], lens ? lens[8] : std::strlen(row[8]));
        if (row[9]) city.assign(row[9], lens ? lens[9] : std::strlen(row[9]));
    }

    mysql_free_result(res);
    return !account.empty();
}

bool ConversationRepository::fetchBootstrap(uint64_t userId, std::string& outJson, std::string& reason) const {
    outJson.clear();
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::string account;
    std::string nickname;
    std::string signature;
    std::string avatar;
    std::string avatarUrl;
    std::string gender;
    std::string birthday;
    std::string country;
    std::string province;
    std::string city;
    if (!queryUserById(conn.raw(),
                       userId,
                       account,
                       nickname,
                       signature,
                       avatar,
                       avatarUrl,
                       gender,
                       birthday,
                       country,
                       province,
                       city)) {
        reason = "USER_NOT_FOUND";
        return false;
    }
    if (avatarUrl.empty()) avatarUrl = avatar;

    std::vector<std::string> friendItems;
    {
        std::string sql =
            "SELECT u.id, u.account, u.nickname, u.signature, u.avatar, u.avatar_path, u.gender, "
            "IFNULL(DATE_FORMAT(u.birthday, '%Y-%m-%d'), ''), u.country, u.province, u.city "
            "FROM friendships f JOIN ";
        sql += cfg_.table;
        sql += " u ON u.id=f.friend_id "
               "WHERE f.user_id=" + std::to_string(userId) + " ORDER BY u.nickname ASC";

        if (mysql_query(conn.raw(), sql.c_str()) != 0) {
            reason = conn.lastError();
            return false;
        }

        MysqlResult res(mysql_store_result(conn.raw()));
        if (!res.valid()) {
            reason = conn.lastError();
            return false;
        }

        MYSQL_ROW row;
        while ((row = res.fetchRow()) != nullptr) {
            unsigned long* lens = res.fetchLengths();
            uint64_t fid = 0;
            parse_uint64_or_zero(row[0], fid);
            std::string fa = row[1] ? std::string(row[1], lens ? lens[1] : std::strlen(row[1])) : "";
            std::string fn = row[2] ? std::string(row[2], lens ? lens[2] : std::strlen(row[2])) : "";
            std::string fs = row[3] ? std::string(row[3], lens ? lens[3] : std::strlen(row[3])) : "";
            std::string fv = row[4] ? std::string(row[4], lens ? lens[4] : std::strlen(row[4])) : "#ffffff";
            std::string fvUrl = row[5] ? std::string(row[5], lens ? lens[5] : std::strlen(row[5])) : "";
            if (fvUrl.empty()) fvUrl = fv;
            const unsigned fg = row[6] ? static_cast<unsigned>(std::strtoul(row[6], nullptr, 10)) : 0;
            std::string fgText = "unknown";
            if (fg == 1) fgText = "male";
            if (fg == 2) fgText = "female";
            std::string fbirthday = row[7] ? std::string(row[7], lens ? lens[7] : std::strlen(row[7])) : "";
            std::string fcountry = row[8] ? std::string(row[8], lens ? lens[8] : std::strlen(row[8])) : "";
            std::string fprovince = row[9] ? std::string(row[9], lens ? lens[9] : std::strlen(row[9])) : "";
            std::string fcity = row[10] ? std::string(row[10], lens ? lens[10] : std::strlen(row[10])) : "";

            friendItems.push_back(simple_json::obj({
                {"user_id", simple_json::num(fid)},
                {"account", simple_json::str(fa)},
                {"nickname", simple_json::str(fn)},
                {"signature", simple_json::str(fs)},
                {"avatar", simple_json::str(fv)},
                {"avatar_url", simple_json::str(fvUrl)},
                {"gender", simple_json::str(fgText)},
                {"birthday", simple_json::str(fbirthday)},
                {"country", simple_json::str(fcountry)},
                {"province", simple_json::str(fprovince)},
                {"city", simple_json::str(fcity)},
            }));
        }
    }

    std::vector<std::string> conversationItems;
    {
        std::string sql =
            "SELECT c.id, c.type, c.title, c.avatar, c.avatar_path, cm.unread_count, "
            "IFNULL(m.id,0), IFNULL(m.content,''), IFNULL(mu.nickname,''), "
            "IFNULL(UNIX_TIMESTAMP(m.created_at), UNIX_TIMESTAMP(c.updated_at)), "
            "(SELECT u2.account FROM conversation_members cm2 JOIN ";
        sql += cfg_.table;
        sql += " u2 ON u2.id=cm2.user_id "
               " WHERE cm2.conversation_id=c.id AND cm2.user_id<>" + std::to_string(userId) + " LIMIT 1), "
               "(SELECT u2.nickname FROM conversation_members cm2 JOIN ";
        sql += cfg_.table;
        sql += " u2 ON u2.id=cm2.user_id "
             " WHERE cm2.conversation_id=c.id AND cm2.user_id<>" + std::to_string(userId) + " LIMIT 1), "
             "(SELECT u2.avatar FROM conversation_members cm2 JOIN ";
         sql += cfg_.table;
         sql += " u2 ON u2.id=cm2.user_id "
             " WHERE cm2.conversation_id=c.id AND cm2.user_id<>" + std::to_string(userId) + " LIMIT 1), "
             "(SELECT u2.avatar_path FROM conversation_members cm2 JOIN ";
        sql += cfg_.table;
        sql += " u2 ON u2.id=cm2.user_id "
               " WHERE cm2.conversation_id=c.id AND cm2.user_id<>" + std::to_string(userId) + " LIMIT 1) "
               "FROM conversation_members cm "
               "JOIN conversations c ON c.id=cm.conversation_id "
               "LEFT JOIN messages m ON m.id=c.last_message_id "
               "LEFT JOIN ";
        sql += cfg_.table;
        sql += " mu ON mu.id=m.sender_user_id "
               "WHERE cm.user_id=" + std::to_string(userId) + " "
               "ORDER BY IFNULL(m.created_at, c.updated_at) DESC";

        if (mysql_query(conn.raw(), sql.c_str()) != 0) {
            reason = conn.lastError();
            return false;
        }

        MysqlResult res(mysql_store_result(conn.raw()));
        if (!res.valid()) {
            reason = conn.lastError();
            return false;
        }

        MYSQL_ROW row;
        while ((row = res.fetchRow()) != nullptr) {
            unsigned long* lens = res.fetchLengths();

            uint64_t convId = 0;
            uint64_t lastMsgId = 0;
            uint64_t lastTs = 0;
            uint32_t unread = 0;
            unsigned type = row[1] ? static_cast<unsigned>(std::strtoul(row[1], nullptr, 10)) : 0;
            parse_uint64_or_zero(row[0], convId);
            parse_uint32_or_zero(row[5], unread);
            parse_uint64_or_zero(row[6], lastMsgId);
            parse_uint64_or_zero(row[9], lastTs);

            std::string title = row[2] ? std::string(row[2], lens ? lens[2] : std::strlen(row[2])) : "";
            std::string cav = row[3] ? std::string(row[3], lens ? lens[3] : std::strlen(row[3])) : "#ffffff";
            std::string cavUrl = row[4] ? std::string(row[4], lens ? lens[4] : std::strlen(row[4])) : "";
            std::string lastContent = row[7] ? std::string(row[7], lens ? lens[7] : std::strlen(row[7])) : "";
            std::string lastSender = row[8] ? std::string(row[8], lens ? lens[8] : std::strlen(row[8])) : "";
            std::string peerAccount = row[10] ? std::string(row[10], lens ? lens[10] : std::strlen(row[10])) : "";
            std::string peerNickname = row[11] ? std::string(row[11], lens ? lens[11] : std::strlen(row[11])) : "";
            std::string peerAvatar = row[12] ? std::string(row[12], lens ? lens[12] : std::strlen(row[12])) : "#ffffff";
            std::string peerAvatarUrl = row[13] ? std::string(row[13], lens ? lens[13] : std::strlen(row[13])) : "";
            if (cavUrl.empty()) cavUrl = cav;

            if (type == 1) {
                title = peerNickname.empty() ? peerAccount : peerNickname;
                if (!peerAvatar.empty()) cav = peerAvatar;
                if (!peerAvatarUrl.empty()) {
                    cavUrl = peerAvatarUrl;
                } else {
                    cavUrl = cav;
                }
            }

            if (type == 2 && lastMsgId != 0 && lastSender.empty()) {
                lastSender = "未知用户";
            }

            std::string previewText = lastContent;
            if (type == 2 && !lastContent.empty()) {
                previewText = lastSender.empty() ? lastContent : (lastSender + "：" + lastContent);
            }

            conversationItems.push_back(simple_json::obj({
                {"conversation_id", simple_json::num(convId)},
                {"type", simple_json::num(static_cast<int>(type))},
                {"title", simple_json::str(title)},
                {"avatar", simple_json::str(cav)},
                {"avatar_url", simple_json::str(cavUrl)},
                {"peer_account", simple_json::str(peerAccount)},
                {"last_message_id", simple_json::num(lastMsgId)},
                {"last_sender", simple_json::str(lastSender)},
                {"last_content", simple_json::str(lastContent)},
                {"preview_text", simple_json::str(previewText)},
                {"last_ts", simple_json::num(lastTs)},
                {"unread", simple_json::num(static_cast<int>(unread))},
            }));
        }
    }

    outJson = simple_json::obj({
        {"self", simple_json::obj({
            {"user_id", simple_json::num(userId)},
            {"account", simple_json::str(account)},
            {"nickname", simple_json::str(nickname)},
            {"signature", simple_json::str(signature)},
            {"avatar", simple_json::str(avatar)},
            {"avatar_url", simple_json::str(avatarUrl)},
            {"gender", simple_json::str(gender)},
            {"birthday", simple_json::str(birthday)},
            {"country", simple_json::str(country)},
            {"province", simple_json::str(province)},
            {"city", simple_json::str(city)},
        })},
        {"friends", simple_json::arr(friendItems)},
        {"conversations", simple_json::arr(conversationItems)},
    });
    return true;
}

bool ConversationRepository::isConversationMember(MYSQL* conn,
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

bool ConversationRepository::queryConversationRole(MYSQL* conn,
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

bool ConversationRepository::renameGroupTitle(uint64_t operatorUserId,
                                              uint64_t conversationId,
                                              const std::string& title,
                                              std::string& outJson,
                                              std::string& reason) const {
    outJson.clear();
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    int role = 0;
    if (!queryConversationRole(conn.raw(), conversationId, operatorUserId, role) || role < 2) {
        reason = "PERMISSION_DENIED";
        return false;
    }

    std::string esc;
    esc.resize(title.size() * 2 + 1);
    const unsigned long n = mysql_real_escape_string(
        conn.raw(),
        esc.data(),
        title.c_str(),
        static_cast<unsigned long>(title.size()));
    esc.resize(n);

    std::string sql = "UPDATE conversations SET title='";
    sql += esc;
    sql += "' WHERE id=";
    sql += std::to_string(conversationId);
    sql += " AND type=2";

    if (mysql_query(conn.raw(), sql.c_str()) != 0) {
        reason = conn.lastError();
        return false;
    }

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"title", simple_json::str(title)},
    });
    return true;
}

bool ConversationRepository::queryConversationUnread(uint64_t userId,
                                                     uint64_t conversationId,
                                                     uint32_t& unread,
                                                     std::string& reason) const {
    unread = 0;
    reason.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    std::string sql = "SELECT unread_count FROM conversation_members WHERE conversation_id=";
    sql += std::to_string(conversationId);
    sql += " AND user_id=";
    sql += std::to_string(userId);
    sql += " LIMIT 1";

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
    if (!row || !row[0]) {
        reason = "NOT_IN_CONVERSATION";
        return false;
    }

    unread = static_cast<uint32_t>(std::strtoul(row[0], nullptr, 10));
    return true;
}

bool ConversationRepository::markConversationRead(uint64_t userId,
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

    bool isMember = false;
    if (!isConversationMember(conn.raw(), conversationId, userId, isMember) || !isMember) {
        reason = "NOT_IN_CONVERSATION";
        return false;
    }

    MysqlTransaction tx(conn.raw());
    if (!tx.begin()) {
        reason = "INTERNAL_ERROR";
        return false;
    }

    std::string sql =
        "UPDATE conversation_members cm "
        "JOIN conversations c ON c.id=cm.conversation_id "
        "SET cm.unread_count=0, cm.last_read_message_id=c.last_message_id "
        "WHERE cm.conversation_id=" + std::to_string(conversationId) +
        " AND cm.user_id=" + std::to_string(userId);

    if (mysql_query(conn.raw(), sql.c_str()) != 0) {
        tx.rollback();
        reason = conn.lastError();
        return false;
    }

    if (!tx.commit()) {
        tx.rollback();
        reason = "INTERNAL_ERROR";
        return false;
    }

    outJson = simple_json::obj({
        {"conversation_id", simple_json::num(conversationId)},
        {"unread", simple_json::num(0)},
    });
    return true;
}
