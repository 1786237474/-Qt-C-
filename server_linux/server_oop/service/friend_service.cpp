#include "friend_service.h"

bool FriendService::addFriendByAccount(uint64_t userId,
									   const std::string& friendAccount,
									   std::string& outJson,
									   std::string& reason) const {
	return repo_.addFriendByAccount(userId, friendAccount, outJson, reason);
}

bool FriendService::createGroup(uint64_t ownerUserId,
								const std::string& groupName,
								const std::vector<std::string>& memberAccounts,
								std::string& outJson,
								std::string& reason,
								std::vector<uint64_t>* affectedUserIds) const {
	return repo_.createGroup(ownerUserId, groupName, memberAccounts, outJson, reason, affectedUserIds);
}

bool FriendService::inviteGroupMembers(uint64_t operatorUserId,
									   uint64_t conversationId,
									   const std::vector<std::string>& memberAccounts,
									   std::string& outJson,
									   std::string& reason,
									   std::vector<uint64_t>* affectedUserIds) const {
	return repo_.inviteGroupMembers(operatorUserId,
									conversationId,
									memberAccounts,
									outJson,
									reason,
									affectedUserIds);
}

bool FriendService::queryFriendIds(uint64_t userId, std::vector<uint64_t>& friendIds, std::string& reason) const {
	return friendshipRepo_.queryFriendIds(userId, friendIds, reason);
}
