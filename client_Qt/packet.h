#pragma once
// [增加] 头文件保护，避免重复包含
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <QtNetwork>

namespace chat {

constexpr uint32_t MAX_BODY_LEN = 1024 * 1024;

enum MsgType : uint8_t {
    MSG_LOGIN = 1,
    MSG_CHAT = 2,
    MSG_LOGOUT = 3,
    MSG_SYS = 4,
    MSG_REGISTER_REQ = 5,   // 新增：注册请求
    MSG_REGISTER_RESP = 6,   // 新增：注册响应
    MSG_LOGIN_OK = 7,      // [增加] 登录成功应答
    MSG_LOGIN_ERROR = 8,   // [增加] 登录失败应答

    // [修改] 与服务端 server_oop/include/packet.h 对齐
    MSG_SYNC_REQ = 20,
    MSG_SYNC_RESP = 21,
    MSG_HISTORY_REQ = 22,
    MSG_HISTORY_RESP = 23,
    MSG_FRIEND_ADD_REQ = 24,
    MSG_FRIEND_ADD_RESP = 25,
    MSG_GROUP_CREATE_REQ = 26,
    MSG_GROUP_CREATE_RESP = 27,
    MSG_GROUP_INVITE_REQ = 28,
    MSG_GROUP_INVITE_RESP = 29,
    MSG_CHAT_EVENT = 30,
    MSG_UNREAD_EVENT = 31,
    MSG_MARK_READ_REQ = 32,
    MSG_MARK_READ_RESP = 33,
    MSG_HEARTBEAT = 34,
    MSG_HEARTBEAT_ACK = 35,
    MSG_GROUP_RENAME_REQ = 36,
    MSG_GROUP_RENAME_RESP = 37,

    MSG_PROFILE_GET_REQ = 40,
    MSG_PROFILE_GET_RESP = 41,
    MSG_PROFILE_UPDATE_REQ = 42,
    MSG_PROFILE_UPDATE_RESP = 43,
    MSG_AVATAR_UPLOAD_REQ = 44,
    MSG_AVATAR_UPLOAD_RESP = 45,
    MSG_PROFILE_EVENT = 46,
    MSG_GROUP_PROFILE_GET_REQ = 47,
    MSG_GROUP_PROFILE_GET_RESP = 48,
    MSG_ATTACHMENT_UPLOAD_REQ = 49,
    MSG_ATTACHMENT_UPLOAD_RESP = 50
};

// [增加] 登录成功后用户资料
struct LoginProfile {
    std::string nickname;
    std::string signature;
    std::string avatar;
};

// [增加] 登录应答结构（可扩展）
struct LoginResponse {
    bool ok = false;
    std::string reason;
    LoginProfile profile;
    std::string mainPageDataJson; // 预留：主页面初始化数据
};

struct Packet {
    MsgType type;
    std::string payload;
};

inline void append_packet(std::vector<char>& out, MsgType type, const std::string& payload) {
    uint32_t body_len = static_cast<uint32_t>(1 + payload.size());
    uint32_t net_len = qToBigEndian(body_len);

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
    uint32_t body_len = qFromBigEndian(net_len);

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