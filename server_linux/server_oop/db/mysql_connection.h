#pragma once

#include <mysql/mysql.h>

#include <string>

class MysqlConnection {
public:
    MysqlConnection();
    ~MysqlConnection();

    MysqlConnection(const MysqlConnection&) = delete;
    MysqlConnection& operator=(const MysqlConnection&) = delete;

    bool connect(const char* host,
                 unsigned int port,
                 const char* user,
                 const char* password,
                 const char* db);

    MYSQL* raw();
    const MYSQL* raw() const;
    std::string lastError() const;

private:
    MYSQL* conn_ = nullptr;
};

class MysqlResult {
public:
    explicit MysqlResult(MYSQL_RES* res = nullptr);
    ~MysqlResult();

    MysqlResult(const MysqlResult&) = delete;
    MysqlResult& operator=(const MysqlResult&) = delete;

    MysqlResult(MysqlResult&& other) noexcept;
    MysqlResult& operator=(MysqlResult&& other) noexcept;

    MYSQL_RES* get() const;
    MYSQL_ROW fetchRow() const;
    unsigned long* fetchLengths() const;
    bool valid() const;

private:
    MYSQL_RES* res_ = nullptr;
};
