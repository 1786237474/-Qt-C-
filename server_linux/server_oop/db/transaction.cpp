#include "transaction.h"

MysqlTransaction::MysqlTransaction(MYSQL* conn) : conn_(conn) {}

MysqlTransaction::~MysqlTransaction() {
    if (active_) {
        mysql_rollback(conn_);
        mysql_autocommit(conn_, 1);
    }
}

bool MysqlTransaction::begin() {
    if (!conn_) return false;
    if (mysql_autocommit(conn_, 0) != 0) return false;
    active_ = true;
    return true;
}

bool MysqlTransaction::commit() {
    if (!active_) return false;
    if (mysql_commit(conn_) != 0) {
        mysql_rollback(conn_);
        mysql_autocommit(conn_, 1);
        active_ = false;
        return false;
    }
    active_ = false;
    return mysql_autocommit(conn_, 1) == 0;
}

void MysqlTransaction::rollback() {
    if (!active_) return;
    mysql_rollback(conn_);
    mysql_autocommit(conn_, 1);
    active_ = false;
}
