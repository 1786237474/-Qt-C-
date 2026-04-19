#include "friendship_repository.h"

#include <cstdlib>
#include <string>

#include "mysql_connection.h"

bool FriendshipRepository::queryFriendIds(uint64_t userId, std::vector<uint64_t>& out, std::string& reason) const {
    reason.clear();
    out.clear();

    MysqlConnection conn;
    if (!conn.connect(cfg_.host, cfg_.port, cfg_.user, cfg_.password, cfg_.db)) {
        reason = "DB_CONNECT_FAIL";
        return false;
    }

    if (!queryFriendIds(conn.raw(), userId, out)) {
        reason = conn.lastError();
        return false;
    }
    return true;
}

bool FriendshipRepository::queryFriendIds(MYSQL* conn, uint64_t userId, std::vector<uint64_t>& out) const {
    out.clear();
    if (!conn) return false;

    const std::string sql = "SELECT friend_id FROM friendships WHERE user_id=" + std::to_string(userId);
    if (mysql_query(conn, sql.c_str()) != 0) return false;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return false;

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        if (!row[0]) continue;
        out.push_back(static_cast<uint64_t>(std::strtoull(row[0], nullptr, 10)));
    }

    mysql_free_result(res);
    return true;
}
