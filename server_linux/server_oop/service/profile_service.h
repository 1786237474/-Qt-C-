#pragma once

#include <cstdint>
#include <string>

#include "profile_repository.h"
#include "protocol_types.h"

class ProfileService {
public:
    explicit ProfileService(ProfileRepository& repo) : repo_(repo) {}

    bool getProfile(uint64_t userId, std::string& outJson, std::string& reason) const;
    bool updateProfile(uint64_t userId,
                       const protocol::ProfileUpdateReq& req,
                       std::string& outJson,
                       std::string& reason) const;
    bool uploadAvatar(uint64_t userId,
                      const protocol::AvatarUploadReq& req,
                      std::string& outJson,
                      std::string& reason) const;
    bool getGroupProfile(uint64_t userId,
                         uint64_t conversationId,
                         std::string& outJson,
                         std::string& reason) const;

private:
    ProfileRepository& repo_;
};
