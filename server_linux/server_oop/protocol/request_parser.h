#pragma once

#include <string>

#include "protocol_types.h"

namespace protocol {

class RequestParser {
public:
    static bool parseRegister(const std::string& payload, RegisterReq& out);
    static bool parseLogin(const std::string& payload, LoginReq& out);
    static bool parseHistory(const std::string& payload, HistoryReq& out);
    static bool parseFriendAdd(const std::string& payload, FriendAddReq& out);
    static bool parseGroupCreate(const std::string& payload, GroupCreateReq& out);
    static bool parseGroupInvite(const std::string& payload, GroupInviteReq& out);
    static bool parseGroupRename(const std::string& payload, GroupRenameReq& out);
    static bool parseMarkRead(const std::string& payload, MarkReadReq& out);
    static bool parseChat(const std::string& payload, ChatReq& out);
    static bool parseProfileGet(const std::string& payload, ProfileGetReq& out);
    static bool parseProfileUpdate(const std::string& payload, ProfileUpdateReq& out);
    static bool parseAvatarUpload(const std::string& payload, AvatarUploadReq& out);
    static bool parseGroupProfileGet(const std::string& payload, GroupProfileGetReq& out);
};

}  // namespace protocol
