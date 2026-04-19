#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "friendship_repository.h"
#include "user_repository.h"

class FriendService {
public:
    FriendService(UserRepository& repo, FriendshipRepository& friendshipRepo)
        : repo_(repo), friendshipRepo_(friendshipRepo) {}

    bool addFriendByAccount(uint64_t userId,
                            const std::string& friendAccount,
                            std::string& outJson,
                            std::string& reason) const;
    bool createGroup(uint64_t ownerUserId,
                     const std::string& groupName,
                     const std::vector<std::string>& memberAccounts,
                     std::string& outJson,
                     std::string& reason,
                     std::vector<uint64_t>* affectedUserIds = nullptr) const;
    bool inviteGroupMembers(uint64_t operatorUserId,
                            uint64_t conversationId,
                            const std::vector<std::string>& memberAccounts,
                            std::string& outJson,
                            std::string& reason,
                            std::vector<uint64_t>* affectedUserIds = nullptr) const;
    bool queryFriendIds(uint64_t userId, std::vector<uint64_t>& friendIds, std::string& reason) const;

    bool healthy() const { return true; }

private:
    UserRepository& repo_;
    FriendshipRepository& friendshipRepo_;
};
