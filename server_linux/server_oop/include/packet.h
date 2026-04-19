#pragma once
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>


namespace chat {

constexpr uint32_t MAX_BODY_LEN = 1024 * 1024;

enum MsgType : uint8_t {
    MSG_LOGIN = 1,
    MSG_CHAT = 2,
    MSG_LOGOUT = 3,
    MSG_SYS = 4,
    MSG_REGISTER_REQ = 5,
    MSG_REGISTER_RESP = 6,
    MSG_LOGIN_OK = 7,
    MSG_LOGIN_ERROR = 8,

    // [新增] 主页面初始化/刷新所需数据。
    MSG_SYNC_REQ = 20,
    MSG_SYNC_RESP = 21,

    // [新增] 历史消息拉取。
    MSG_HISTORY_REQ = 22,
    MSG_HISTORY_RESP = 23,

    // [新增] 好友添加。
    MSG_FRIEND_ADD_REQ = 24,
    MSG_FRIEND_ADD_RESP = 25,

    // [新增] 群聊创建与邀请。
    MSG_GROUP_CREATE_REQ = 26,
    MSG_GROUP_CREATE_RESP = 27,
    MSG_GROUP_INVITE_REQ = 28,
    MSG_GROUP_INVITE_RESP = 29,

    // [新增] 聊天消息推送事件。
    MSG_CHAT_EVENT = 30,

    // [新增] 未读数或会话角标更新。
    MSG_UNREAD_EVENT = 31,

    // [新增] 会话已读回执。
    MSG_MARK_READ_REQ = 32,
    MSG_MARK_READ_RESP = 33,

    // [新增] 心跳保活。
    MSG_HEARTBEAT = 34,
    MSG_HEARTBEAT_ACK = 35,

    // [新增] 群改名。
    MSG_GROUP_RENAME_REQ = 36,
    MSG_GROUP_RENAME_RESP = 37,

    // [新增] 资料查询与更新。
    MSG_PROFILE_GET_REQ = 40,
    MSG_PROFILE_GET_RESP = 41,
    MSG_PROFILE_UPDATE_REQ = 42,
    MSG_PROFILE_UPDATE_RESP = 43,

    // [新增] 头像上传。
    MSG_AVATAR_UPLOAD_REQ = 44,
    MSG_AVATAR_UPLOAD_RESP = 45,

    // [新增] 资料变更事件。
    MSG_PROFILE_EVENT = 46,

    // [新增] 群资料查询。
    MSG_GROUP_PROFILE_GET_REQ = 47,
    MSG_GROUP_PROFILE_GET_RESP = 48
};

struct Packet {
    MsgType type;
    std::string payload;
};

inline void append_packet(std::vector<char>& out, MsgType type, const std::string& payload) {
    uint32_t body_len = static_cast<uint32_t>(1 + payload.size());
    uint32_t net_len = htonl(body_len);

    size_t old = out.size();
    out.resize(old + 4 + body_len);

    std::memcpy(out.data() + old, &net_len, 4);
    out[old + 4] = static_cast<char>(type);
    if (!payload.empty()) {
        std::memcpy(out.data() + old + 5, payload.data(), payload.size());
    }
}

inline bool try_parse_one(std::vector<char>& inbuf, Packet& pkt, bool& fatal_error) {
    fatal_error = false;
    if (inbuf.size() < 4) return false;

    uint32_t net_len = 0;
    std::memcpy(&net_len, inbuf.data(), 4);
    uint32_t body_len = ntohl(net_len);

    if (body_len < 1 || body_len > MAX_BODY_LEN) {
        fatal_error = true;
        return false;
    }
    if (inbuf.size() < 4 + body_len) return false;

    pkt.type = static_cast<MsgType>(static_cast<uint8_t>(inbuf[4]));
    pkt.payload.assign(inbuf.data() + 5, inbuf.data() + 4 + body_len);
    inbuf.erase(inbuf.begin(), inbuf.begin() + 4 + body_len);
    return true;
}

} // namespace chat