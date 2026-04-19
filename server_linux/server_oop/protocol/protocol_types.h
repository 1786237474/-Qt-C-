#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace protocol {

namespace code {
constexpr const char* OK = "OK";
constexpr const char* BAD_PAYLOAD = "BAD_PAYLOAD";
constexpr const char* NOT_LOGGED_IN = "NOT_LOGGED_IN";
constexpr const char* ACCOUNT_EXISTS = "ACCOUNT_EXISTS";
constexpr const char* ACCOUNT_NOT_FOUND = "ACCOUNT_NOT_FOUND";
constexpr const char* WRONG_PASSWORD = "WRONG_PASSWORD";
constexpr const char* DB_CONNECT_FAIL = "DB_CONNECT_FAIL";
constexpr const char* NOT_IN_CONVERSATION = "NOT_IN_CONVERSATION";
constexpr const char* NOT_IN_GROUP = "NOT_IN_GROUP";
constexpr const char* PEER_NOT_FOUND = "PEER_NOT_FOUND";
constexpr const char* DIRECT_CONVERSATION_FAIL = "DIRECT_CONVERSATION_FAIL";
constexpr const char* INTERNAL_ERROR = "INTERNAL_ERROR";
constexpr const char* PROFILE_NOT_FOUND = "PROFILE_NOT_FOUND";
constexpr const char* INVALID_NICKNAME = "INVALID_NICKNAME";
constexpr const char* INVALID_SIGNATURE = "INVALID_SIGNATURE";
constexpr const char* INVALID_GENDER = "INVALID_GENDER";
constexpr const char* INVALID_BIRTHDAY = "INVALID_BIRTHDAY";
constexpr const char* INVALID_AVATAR = "INVALID_AVATAR";
constexpr const char* AVATAR_TOO_LARGE = "AVATAR_TOO_LARGE";
constexpr const char* AVATAR_UPLOAD_FAIL = "AVATAR_UPLOAD_FAIL";
constexpr const char* PROFILE_UPDATE_FAIL = "PROFILE_UPDATE_FAIL";
constexpr const char* GROUP_NOT_FOUND = "GROUP_NOT_FOUND";
}  // namespace code

enum class ChatKind {
    Direct,
    Group
};

struct RegisterReq {
    std::string account;
    std::string password;
    std::string nickname;
};

struct LoginReq {
    std::string account;
    std::string password;
};

struct HistoryReq {
    uint64_t conversationId = 0;
    uint64_t beforeMessageId = 0;
    int limit = 30;
};

struct FriendAddReq {
    std::string friendAccount;
};

struct GroupCreateReq {
    std::string groupName;
    std::vector<std::string> memberAccounts;
};

struct GroupInviteReq {
    uint64_t conversationId = 0;
    std::vector<std::string> memberAccounts;
};

struct GroupRenameReq {
    uint64_t conversationId = 0;
    std::string title;
};

struct MarkReadReq {
    uint64_t conversationId = 0;
};

struct ChatReq {
    ChatKind kind = ChatKind::Direct;
    std::string peerAccount;
    uint64_t conversationId = 0;
    std::string content;
};

struct UserProfileData {
    uint64_t userId = 0;
    std::string account;
    std::string nickname;
    std::string signature;
    std::string avatarUrl;
    std::string gender;
    std::string birthday;
    std::string country;
    std::string province;
    std::string city;
};

struct ProfileGetReq {
};

struct ProfileUpdateReq {
    bool hasNickname = false;
    bool hasSignature = false;
    bool hasAvatarUrl = false;
    bool hasGender = false;
    bool hasBirthday = false;
    bool hasCountry = false;
    bool hasProvince = false;
    bool hasCity = false;

    std::string nickname;
    std::string signature;
    std::string avatarUrl;
    std::string gender;
    std::string birthday;
    std::string country;
    std::string province;
    std::string city;
};

struct AvatarUploadReq {
    std::string fileName;
    std::string mimeType;
    std::string contentBase64;
};

struct GroupProfileGetReq {
    uint64_t conversationId = 0;
};

struct GroupProfileData {
    uint64_t conversationId = 0;
    std::string groupName;
    std::string avatarUrl;
    uint32_t memberCount = 0;
    uint64_t ownerUserId = 0;
    std::string description;
    uint64_t createdAt = 0;
};

}  // namespace protocol
