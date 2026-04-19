#pragma once

#include <cstdint>
#include <string>

#include "auth_repository.h"

class AuthService {
public:
    explicit AuthService(AuthRepository& repo) : repo_(repo) {}

    bool registerUser(const std::string& account,
                      const std::string& password,
                      const std::string& nickname,
                      std::string& reason) const;

    bool login(const std::string& account,
               const std::string& password,
               uint64_t& userId,
               LoginProfile& profile,
               std::string& reason) const;

    bool healthy() const { return true; }

private:
    AuthRepository& repo_;
};
