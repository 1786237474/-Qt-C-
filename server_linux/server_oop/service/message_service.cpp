#include "message_service.h"

bool MessageService::fetchHistory(uint64_t userId,
							  uint64_t conversationId,
							  uint64_t beforeMessageId,
							  int limit,
							  std::string& outJson,
							  std::string& reason) const {
	return repo_.fetchHistory(userId, conversationId, beforeMessageId, limit, outJson, reason);
}

bool MessageService::sendDirectMessage(uint64_t senderUserId,
									   const std::string& peerAccount,
									   const std::string& content,
									   ChatEventResult& result,
									   std::string& reason) const {
	return repo_.sendDirectMessage(senderUserId, peerAccount, content, result, reason);
}

bool MessageService::sendGroupMessage(uint64_t senderUserId,
									  uint64_t conversationId,
									  const std::string& content,
									  ChatEventResult& result,
									  std::string& reason) const {
	return repo_.sendGroupMessage(senderUserId, conversationId, content, result, reason);
}
