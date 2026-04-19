#pragma once

#include <cstdint>
#include <string>

#include "protocol_types.h"
#include "user_repository.h"

class ProfileRepository {
public:
    explicit ProfileRepository(UserRepository::MysqlConfig cfg) : cfg_(cfg) {}

    bool getUserProfile(uint64_t userId, std::string& outJson, std::string& reason) const;
    bool updateUserProfile(uint64_t userId,
                           const protocol::ProfileUpdateReq& req,
                           std::string& outJson,
                           std::string& reason) const;
    bool saveAvatar(uint64_t userId,
                    const protocol::AvatarUploadReq& req,
                    std::string& outJson,
                    std::string& reason) const;
    bool getGroupProfile(uint64_t userId,
                         uint64_t conversationId,
                         std::string& outJson,
                         std::string& reason) const;

private:
    UserRepository::MysqlConfig cfg_;
};
