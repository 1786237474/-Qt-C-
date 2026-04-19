#include "mysql_connection.h"

MysqlConnection::MysqlConnection() : conn_(mysql_init(nullptr)) {}

MysqlConnection::~MysqlConnection() {
    if (conn_) {
        mysql_close(conn_);
    }
}

bool MysqlConnection::connect(const char* host,
                              unsigned int port,
                              const char* user,
                              const char* password,
                              const char* db) {
    if (!conn_) return false;
    mysql_options(conn_, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    return mysql_real_connect(conn_, host, user, password, db, port, nullptr, 0) != nullptr;
}

MYSQL* MysqlConnection::raw() {
    return conn_;
}

const MYSQL* MysqlConnection::raw() const {
    return conn_;
}

std::string MysqlConnection::lastError() const {
    if (!conn_) return "mysql_init failed";
    return mysql_error(conn_);
}

MysqlResult::MysqlResult(MYSQL_RES* res) : res_(res) {}

MysqlResult::~MysqlResult() {
    if (res_) mysql_free_result(res_);
}

MysqlResult::MysqlResult(MysqlResult&& other) noexcept : res_(other.res_) {
    other.res_ = nullptr;
}

MysqlResult& MysqlResult::operator=(MysqlResult&& other) noexcept {
    if (this == &other) return *this;
    if (res_) mysql_free_result(res_);
    res_ = other.res_;
    other.res_ = nullptr;
    return *this;
}

MYSQL_RES* MysqlResult::get() const {
    return res_;
}

MYSQL_ROW MysqlResult::fetchRow() const {
    return res_ ? mysql_fetch_row(res_) : nullptr;
}

unsigned long* MysqlResult::fetchLengths() const {
    return res_ ? mysql_fetch_lengths(res_) : nullptr;
}

bool MysqlResult::valid() const {
    return res_ != nullptr;
}
