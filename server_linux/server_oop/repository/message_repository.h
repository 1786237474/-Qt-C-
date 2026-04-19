#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "user_repository.h"

class MessageRepository {
public:
    explicit MessageRepository(UserRepository::MysqlConfig cfg) : cfg_(cfg) {}

    bool fetchHistory(uint64_t userId,
                      uint64_t conversationId,
                      uint64_t beforeMessageId,
                      int limit,
                      std::string& outJson,
                      std::string& reason) const;

    bool sendDirectMessage(uint64_t senderUserId,
                           const std::string& peerAccount,
                           const std::string& content,
                           ChatEventResult& result,
                           std::string& reason) const;

    bool sendGroupMessage(uint64_t senderUserId,
                          uint64_t conversationId,
                          const std::string& content,
                          ChatEventResult& result,
                          std::string& reason) const;

private:
    UserRepository::MysqlConfig cfg_;

    bool queryUserByAccount(MYSQL* conn,
                            const std::string& account,
                            uint64_t& userId,
                            std::string& nickname,
                            std::string& signature,
                            std::string& avatar) const;
    bool queryUserById(MYSQL* conn,
                       uint64_t userId,
                       std::string& account,
                       std::string& nickname,
                       std::string& signature,
                       std::string& avatar) const;
    bool ensureDirectConversation(MYSQL* conn,
                                  uint64_t userA,
                                  uint64_t userB,
                                  uint64_t& conversationId) const;
    bool upsertConversationMember(MYSQL* conn,
                                  uint64_t conversationId,
                                  uint64_t userId) const;
    bool isConversationMember(MYSQL* conn,
                              uint64_t conversationId,
                              uint64_t userId,
                              bool& isMember) const;
    bool insertMessage(MYSQL* conn,
                       uint64_t conversationId,
                       uint64_t senderUserId,
                       const std::string& content,
                       uint64_t& messageId,
                       uint64_t& createdAt) const;
    bool queryConversationMembers(MYSQL* conn,
                                  uint64_t conversationId,
                                  std::vector<uint64_t>& userIds) const;
    bool updateUnreadOnMessage(MYSQL* conn,
                               uint64_t conversationId,
                               uint64_t senderUserId,
                               std::vector<uint64_t>& receivers) const;
};
