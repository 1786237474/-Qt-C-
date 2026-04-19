#pragma once

#include <cstdint>
#include <string>

#include "message_repository.h"

class MessageService {
public:
    explicit MessageService(MessageRepository& repo) : repo_(repo) {}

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

    bool healthy() const { return true; }

private:
    MessageRepository& repo_;
};
