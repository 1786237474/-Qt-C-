#pragma once

#include <cstdint>
#include <string>

#include "user_repository.h"

class AuthRepository {
public:
    explicit AuthRepository(UserRepository::MysqlConfig cfg);

    bool registerUser(const std::string& account,
                      const std::string& password,
                      const std::string& nickname,
                      std::string& reason) const;

    bool login(const std::string& account,
               const std::string& password,
               uint64_t& userId,
               LoginProfile& profile,
               std::string& reason) const;

private:
    UserRepository::MysqlConfig cfg_;

    MYSQL* openMysql() const;
    bool accountExists(MYSQL* conn, const std::string& account, bool& exists) const;
    bool insertUser(MYSQL* conn,
                    const std::string& account,
                    const std::string& passwordHash,
                    const std::string& nickname) const;
    bool queryLoginUser(MYSQL* conn,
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
                        std::string& city) const;

    static bool hashPasswordArgon2id(const std::string& plain, std::string& outHash);
    static bool verifyPasswordArgon2id(const std::string& plain, const std::string& storedHash);
};
