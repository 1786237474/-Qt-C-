#include "conversation_service.h"

bool ConversationService::fetchBootstrap(uint64_t userId, std::string& outJson, std::string& reason) const {
	return conversationRepo_.fetchBootstrap(userId, outJson, reason);
}

bool ConversationService::markConversationRead(uint64_t userId,
											   uint64_t conversationId,
											   std::string& outJson,
											   std::string& reason) const {
	return conversationRepo_.markConversationRead(userId, conversationId, outJson, reason);
}

bool ConversationService::queryConversationUnread(uint64_t userId,
												  uint64_t conversationId,
												  uint32_t& unread,
												  std::string& reason) const {
	return conversationRepo_.queryConversationUnread(userId, conversationId, unread, reason);
}

bool ConversationService::renameGroupTitle(uint64_t operatorUserId,
										   uint64_t conversationId,
										   const std::string& newTitle,
										   std::string& outJson,
										   std::string& reason) const {
	return conversationRepo_.renameGroupTitle(operatorUserId, conversationId, newTitle, outJson, reason);
}
