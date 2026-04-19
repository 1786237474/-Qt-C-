#pragma once

#include <mysql/mysql.h>

class MysqlTransaction {
public:
    explicit MysqlTransaction(MYSQL* conn);
    ~MysqlTransaction();

    MysqlTransaction(const MysqlTransaction&) = delete;
    MysqlTransaction& operator=(const MysqlTransaction&) = delete;

    bool begin();
    bool commit();
    void rollback();

private:
    MYSQL* conn_ = nullptr;
    bool active_ = false;
};
