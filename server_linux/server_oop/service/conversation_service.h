#pragma once

#include <cstdint>
#include <string>

#include "conversation_repository.h"

class ConversationService {
public:
    explicit ConversationService(ConversationRepository& conversationRepo)
        : conversationRepo_(conversationRepo) {}

    bool fetchBootstrap(uint64_t userId, std::string& outJson, std::string& reason) const;
    bool markConversationRead(uint64_t userId,
                              uint64_t conversationId,
                              std::string& outJson,
                              std::string& reason) const;
    bool queryConversationUnread(uint64_t userId,
                                 uint64_t conversationId,
                                 uint32_t& unread,
                                 std::string& reason) const;
    bool renameGroupTitle(uint64_t operatorUserId,
                          uint64_t conversationId,
                          const std::string& newTitle,
                          std::string& outJson,
                          std::string& reason) const;

    bool healthy() const { return true; }

private:
    ConversationRepository& conversationRepo_;
};
