#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "user_repository.h"

class FriendshipRepository {
public:
    explicit FriendshipRepository(UserRepository::MysqlConfig cfg) : cfg_(cfg) {}

    bool queryFriendIds(uint64_t userId, std::vector<uint64_t>& out, std::string& reason) const;
    bool queryFriendIds(MYSQL* conn, uint64_t userId, std::vector<uint64_t>& out) const;

private:
    UserRepository::MysqlConfig cfg_;
};
