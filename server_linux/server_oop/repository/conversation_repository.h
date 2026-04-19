#pragma once

#include <cstdint>
#include <string>

#include "user_repository.h"

class ConversationRepository {
public:
    explicit ConversationRepository(UserRepository::MysqlConfig cfg) : cfg_(cfg) {}

    bool fetchBootstrap(uint64_t userId, std::string& outJson, std::string& reason) const;

    bool renameGroupTitle(uint64_t operatorUserId,
                          uint64_t conversationId,
                          const std::string& title,
                          std::string& outJson,
                          std::string& reason) const;
    bool queryConversationUnread(uint64_t userId,
                                 uint64_t conversationId,
                                 uint32_t& unread,
                                 std::string& reason) const;
    bool markConversationRead(uint64_t userId,
                              uint64_t conversationId,
                              std::string& outJson,
                              std::string& reason) const;

private:
    UserRepository::MysqlConfig cfg_;

    bool queryUserById(MYSQL* conn,
                       uint64_t userId,
                       std::string& account,
                       std::string& nickname,
                       std::string& signature,
                       std::string& avatar,
                       std::string& avatarUrl,
                       std::string& gender,
                       std::string& birthday,
                       std::string& country,
                       std::string& province,
                       std::string& city) const;
    bool isConversationMember(MYSQL* conn, uint64_t conversationId, uint64_t userId, bool& isMember) const;
    bool queryConversationRole(MYSQL* conn, uint64_t conversationId, uint64_t userId, int& role) const;
};
