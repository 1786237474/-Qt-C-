#include "chat_server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <ctime>
#include <utility>

#include "request_parser.h"
#include "response_builder.h"
#include "logger.h"
#include "simple_json.h"

using protocol::RequestParser;
using protocol::ResponseBuilder;

namespace {

std::string errnoMessage(const char* op) {
    return std::string(op) + ": " + std::strerror(errno);
}

uint64_t unixNow() {
    return static_cast<uint64_t>(std::time(nullptr));
}

uint64_t extractConversationId(const std::string& json) {
    const std::string key = "\"conversation_id\":";
    const size_t p = json.find(key);
    if (p == std::string::npos) return 0;
    const size_t begin = p + key.size();
    size_t end = begin;
    while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) {
        ++end;
    }
    if (end == begin) return 0;
    return static_cast<uint64_t>(std::strtoull(json.substr(begin, end - begin).c_str(), nullptr, 10));
}

uint64_t extractUnsignedField(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\":";
    const size_t p = json.find(pattern);
    if (p == std::string::npos) return 0;
    const size_t begin = p + pattern.size();
    size_t end = begin;
    while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) {
        ++end;
    }
    if (end == begin) return 0;
    return static_cast<uint64_t>(std::strtoull(json.substr(begin, end - begin).c_str(), nullptr, 10));
}

std::string payloadPreview(const std::string& payload) {
    static constexpr size_t kMax = 200;
    if (payload.size() <= kMax) return payload;
    return payload.substr(0, kMax) + "...";
}

}  // namespace

ChatServer::ChatServer(AuthService& authService,
                                             ConversationService& conversationService,
                                             FriendService& friendService,
                                             MessageService& messageService,
                                             ProfileService& profileService)
        : cfg_(RuntimeConfig{}),
            authService_(authService),
            conversationService_(conversationService),
            friendService_(friendService),
            messageService_(messageService),
            profileService_(profileService) {}

ChatServer::ChatServer(AuthService& authService,
                                             ConversationService& conversationService,
                                             FriendService& friendService,
                                             MessageService& messageService,
                                             ProfileService& profileService,
                                             RuntimeConfig cfg)
        : cfg_(std::move(cfg)),
            authService_(authService),
            conversationService_(conversationService),
            friendService_(friendService),
            messageService_(messageService),
            profileService_(profileService) {}

ChatServer::~ChatServer() {
    for (const auto& kv : clients_) {
        close(kv.first);
    }
    if (listenFd_ >= 0) {
        close(listenFd_);
    }
}

bool ChatServer::setNonBlocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool ChatServer::init() {
    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) {
        Logger::error(errnoMessage("socket"));
        return false;
    }

    int opt = 1;
    if (setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        Logger::error(errnoMessage("setsockopt SO_REUSEADDR"));
        return false;
    }

    if (!setNonBlocking(listenFd_)) {
        Logger::error(errnoMessage("set listen non-blocking"));
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(cfg_.port));

    if (bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        Logger::error(errnoMessage("bind"));
        return false;
    }

    if (listen(listenFd_, cfg_.backlog) < 0) {
        Logger::error(errnoMessage("listen"));
        return false;
    }

    Logger::info("chat server listening on 0.0.0.0:" + std::to_string(cfg_.port));
    return true;
}

bool ChatServer::queuePacket(int fd, chat::MsgType type, const std::string& payload) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) {
        return false;
    }

    std::vector<char> pkt;
    chat::append_packet(pkt, type, payload);

    ClientCtx& cli = it->second;
    if (cli.outbuf.size() + pkt.size() > cfg_.maxOutbufBytes) {
        closeClient(fd, cli.name + " closed: slow client outbuf overflow", true);
        return false;
    }

    cli.outbuf.insert(cli.outbuf.end(), pkt.begin(), pkt.end());
    return true;
}

bool ChatServer::flushOutbuf(int fd, ClientCtx& cli) {
    while (!cli.outbuf.empty()) {
        const ssize_t n = send(fd, cli.outbuf.data(), cli.outbuf.size(), 0);
        if (n > 0) {
            cli.outbuf.erase(cli.outbuf.begin(), cli.outbuf.begin() + n);
            continue;
        }
        if (n == 0) {
            return false;
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return true;
        }
        return false;
    }
    return true;
}

bool ChatServer::recvIntoBuffer(int fd, std::vector<char>& inbuf) {
    char tmp[kRecvBuf];
    while (true) {
        const ssize_t n = recv(fd, tmp, sizeof(tmp), 0);
        if (n > 0) {
            inbuf.insert(inbuf.end(), tmp, tmp + n);
            if (n < static_cast<ssize_t>(sizeof(tmp))) {
                return true;
            }
            continue;
        }
        if (n == 0) {
            return false;
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return true;
        }
        return false;
    }
}

bool ChatServer::allowRequestRate(ClientCtx& cli) {
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - cli.rateWindowBegin).count();
    if (elapsed >= 1) {
        cli.rateWindowBegin = now;
        cli.requestsInWindow = 0;
    }

    ++cli.requestsInWindow;
    return cli.requestsInWindow <= cfg_.maxRequestsPerSec;
}

void ChatServer::cleanupIdleClients() {
    std::vector<int> expired;
    const auto now = std::chrono::steady_clock::now();
    for (const auto& kv : clients_) {
        const auto idle = std::chrono::duration_cast<std::chrono::seconds>(now - kv.second.lastActiveAt).count();
        if (idle > cfg_.heartbeatTimeoutSec) {
            expired.push_back(kv.first);
        }
    }

    for (int fd : expired) {
        closeClient(fd, "connection timeout", true);
    }
}

void ChatServer::run() {
    while (true) {
        fd_set readfds;
        fd_set writefds;
        FD_ZERO(&readfds);
        FD_ZERO(&writefds);

        FD_SET(listenFd_, &readfds);
        int maxfd = listenFd_;

        for (const auto& kv : clients_) {
            FD_SET(kv.first, &readfds);
            if (!kv.second.outbuf.empty()) {
                FD_SET(kv.first, &writefds);
            }
            if (kv.first > maxfd) {
                maxfd = kv.first;
            }
        }

        timeval tv{};
        tv.tv_sec = cfg_.selectTimeoutSec;
        tv.tv_usec = 0;

        const int ready = select(maxfd + 1, &readfds, &writefds, nullptr, &tv);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            Logger::error(errnoMessage("select"));
            return;
        }

        cleanupIdleClients();

        if (FD_ISSET(listenFd_, &readfds)) {
            handleAccept();
        }

        std::vector<int> fds;
        fds.reserve(clients_.size());
        for (const auto& kv : clients_) {
            fds.push_back(kv.first);
        }

        for (int fd : fds) {
            if (FD_ISSET(fd, &readfds)) {
                handleReadableClient(fd);
            }
        }

        for (int fd : fds) {
            if (FD_ISSET(fd, &writefds)) {
                handleWritableClient(fd);
            }
        }
    }
}

void ChatServer::closeClient(int fd, const std::string& reason, bool broadcastIfLoggedIn) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) {
        return;
    }

    const std::string name = it->second.name;
    const bool shouldBroadcast = broadcastIfLoggedIn && it->second.loggedIn;
    const uint64_t userId = it->second.userId;

    close(fd);
    clients_.erase(it);

    if (userId != 0) {
        auto onlineIt = onlineFdByUserId_.find(userId);
        if (onlineIt != onlineFdByUserId_.end() && onlineIt->second == fd) {
            onlineFdByUserId_.erase(onlineIt);
        }
    }

    Logger::info(reason);
    if (shouldBroadcast && userId != 0) {
        notifyFriendsPresence(userId, "offline", unixNow());
    }
}

void ChatServer::broadcast(int senderFd, chat::MsgType type, const std::string& msg) {
    for (const auto& kv : clients_) {
        if (kv.first == senderFd) {
            continue;
        }
        if (!queuePacket(kv.first, type, msg)) {
            Logger::warn("broadcast push failed fd=" + std::to_string(kv.first));
        }
    }
}

void ChatServer::handleAccept() {
    while (true) {
        sockaddr_in caddr{};
        socklen_t clen = sizeof(caddr);
        const int cfd = accept(listenFd_, reinterpret_cast<sockaddr*>(&caddr), &clen);
        if (cfd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return;
            if (errno == EINTR) continue;
            return;
        }

        if (!setNonBlocking(cfd)) {
            close(cfd);
            continue;
        }

        ClientCtx ctx;
        ctx.name = "user#" + std::to_string(cfd);
        ctx.lastActiveAt = std::chrono::steady_clock::now();
        ctx.rateWindowBegin = std::chrono::steady_clock::now();
        clients_.emplace(cfd, std::move(ctx));

        const std::string ip = inet_ntoa(caddr.sin_addr);
        const uint16_t port = ntohs(caddr.sin_port);
        Logger::info("new client fd=" + std::to_string(cfd) + " from " + ip + ":" + std::to_string(port));
    }
}

void ChatServer::handleReadableClient(int fd) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) {
        return;
    }

    ClientCtx& cli = it->second;
    if (!recvIntoBuffer(fd, cli.inbuf)) {
        closeClient(fd, cli.name + " left (disconnect)", true);
        return;
    }
    cli.lastActiveAt = std::chrono::steady_clock::now();

    while (true) {
        chat::Packet pkt;
        bool fatalError = false;
        if (!chat::try_parse_one(cli.inbuf, pkt, fatalError)) {
            if (fatalError) {
                Logger::warn("illegal request packet from " + cli.name);
                closeClient(fd, cli.name + " sent invalid packet, closed", true);
            }
            return;
        }

        if (!allowRequestRate(cli)) {
            Logger::warn("rate limited client " + cli.name);
            replyError(fd, chat::MSG_SYS, "RATE_LIMITED", "请求过于频繁");
            closeClient(fd, cli.name + " disconnected by rate limit", false);
            return;
        }

        if (!processOnePacket(fd, cli, pkt)) {
            return;
        }
    }
}

void ChatServer::handleWritableClient(int fd) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) {
        return;
    }

    if (!flushOutbuf(fd, it->second)) {
        closeClient(fd, it->second.name + " left (send fail)", true);
    }
}

bool ChatServer::replyOk(int fd, chat::MsgType type, const std::string& dataJson) {
    const bool ok = queuePacket(fd, type, ResponseBuilder::ok(dataJson));
    if (!ok) {
        Logger::warn("push failed (ok) fd=" + std::to_string(fd) + " type=" + std::to_string(static_cast<int>(type)));
    }
    return ok;
}

bool ChatServer::replyError(int fd, chat::MsgType type, const std::string& code, const std::string& message) {
    const bool ok = queuePacket(fd, type, ResponseBuilder::err(code, message));
    if (!ok) {
        Logger::warn("push failed (error) fd=" + std::to_string(fd) + " type=" + std::to_string(static_cast<int>(type)));
    }
    return ok;
}

bool ChatServer::requireLogin(int fd, const ClientCtx& cli, chat::MsgType type) {
    if (cli.loggedIn && cli.userId != 0) {
        return true;
    }
    replyError(fd, type, protocol::code::NOT_LOGGED_IN, "请先登录");
    return false;
}

void ChatServer::kickIfDuplicateLogin(uint64_t userId, int newFd) {
    auto it = onlineFdByUserId_.find(userId);
    if (it == onlineFdByUserId_.end()) {
        return;
    }

    const int oldFd = it->second;
    if (oldFd == newFd) {
        return;
    }

    if (!queuePacket(oldFd, chat::MSG_SYS, ResponseBuilder::err("LOGIN_REPLACED", "账号已在其他设备登录"))) {
        Logger::warn("push failed while kicking duplicated login oldFd=" + std::to_string(oldFd));
    }

    auto oldIt = clients_.find(oldFd);
    if (oldIt != clients_.end()) {
        flushOutbuf(oldFd, oldIt->second);
    }

    closeClient(oldFd, "duplicate login kicked old connection", false);
}

void ChatServer::pushToUser(uint64_t userId, chat::MsgType type, const std::string& payload) {
    auto it = onlineFdByUserId_.find(userId);
    if (it == onlineFdByUserId_.end()) {
        return;
    }
    if (!queuePacket(it->second, type, payload)) {
        Logger::warn("push failed userId=" + std::to_string(userId) + " fd=" + std::to_string(it->second));
    }
}

void ChatServer::pushToUserOtherSessions(uint64_t userId,
                                         int excludeFd,
                                         chat::MsgType type,
                                         const std::string& payload) {
    for (const auto& kv : clients_) {
        if (kv.first == excludeFd) continue;
        const ClientCtx& cli = kv.second;
        if (!cli.loggedIn || cli.userId != userId) continue;
        if (!queuePacket(kv.first, type, payload)) {
            Logger::warn("push other session failed userId=" + std::to_string(userId) +
                         " fd=" + std::to_string(kv.first));
        }
    }
}

void ChatServer::pushUnreadChanged(uint64_t userId, uint64_t conversationId) {
    auto it = onlineFdByUserId_.find(userId);
    if (it == onlineFdByUserId_.end()) {
        return;
    }

    std::string reason;
    uint32_t unread = 0;
    if (!conversationService_.queryConversationUnread(userId, conversationId, unread, reason)) {
        Logger::warn("query unread failed userId=" + std::to_string(userId) + " reason=" + reason);
        return;
    }

    const std::string payload = ResponseBuilder::event(
        "conversation_unread_changed",
        simple_json::obj({
            {"mode", simple_json::str("incremental")},
            {"conversation_id", simple_json::num(conversationId)},
            {"unread", simple_json::num(static_cast<int>(unread))},
        }));
    if (!queuePacket(it->second, chat::MSG_UNREAD_EVENT, payload)) {
        Logger::warn("push unread event failed userId=" + std::to_string(userId) + " fd=" + std::to_string(it->second));
    }
}

void ChatServer::pushEvent(uint64_t userId, const std::string& event, const std::string& dataJson) {
    auto it = onlineFdByUserId_.find(userId);
    if (it == onlineFdByUserId_.end()) {
        return;
    }

    const std::string payload = ResponseBuilder::event(event, dataJson);
    if (!queuePacket(it->second, chat::MSG_CHAT_EVENT, payload)) {
        Logger::warn("push event failed userId=" + std::to_string(userId) + " event=" + event);
    }
}

void ChatServer::notifyFriendsPresence(uint64_t userId, const std::string& status, uint64_t lastSeen) {
    std::vector<uint64_t> friendIds;
    std::string reason;
    if (!friendService_.queryFriendIds(userId, friendIds, reason)) {
        Logger::warn("query friend ids failed userId=" + std::to_string(userId) + " reason=" + reason);
        return;
    }

    const std::string data = simple_json::obj({
        {"user_id", simple_json::num(userId)},
        {"status", simple_json::str(status)},
        {"last_seen", simple_json::num(lastSeen)},
    });
    for (uint64_t fid : friendIds) {
        pushEvent(fid, "online_status_changed", data);
    }
}

std::string ChatServer::mapRepoCode(const std::string& code) {
    if (code == "REGISTER_FAIL") return protocol::code::INTERNAL_ERROR;
    if (code == "INTERNAL_ERROR") return protocol::code::INTERNAL_ERROR;
    if (code == "DB_CONNECT_FAIL") return protocol::code::DB_CONNECT_FAIL;
    if (code == "ACCOUNT_EXISTS") return protocol::code::ACCOUNT_EXISTS;
    if (code == "ACCOUNT_NOT_FOUND") return protocol::code::ACCOUNT_NOT_FOUND;
    if (code == "WRONG_PASSWORD") return protocol::code::WRONG_PASSWORD;
    if (code == "NOT_IN_CONVERSATION") return protocol::code::NOT_IN_CONVERSATION;
    if (code == "NOT_IN_GROUP") return protocol::code::NOT_IN_GROUP;
    if (code == "PEER_NOT_FOUND") return protocol::code::PEER_NOT_FOUND;
    if (code == "DIRECT_CONVERSATION_FAIL") return protocol::code::DIRECT_CONVERSATION_FAIL;
    if (code == "PERMISSION_DENIED") return "PERMISSION_DENIED";
    if (code == "PROFILE_NOT_FOUND") return protocol::code::PROFILE_NOT_FOUND;
    if (code == "INVALID_NICKNAME") return protocol::code::INVALID_NICKNAME;
    if (code == "INVALID_SIGNATURE") return protocol::code::INVALID_SIGNATURE;
    if (code == "INVALID_GENDER") return protocol::code::INVALID_GENDER;
    if (code == "INVALID_BIRTHDAY") return protocol::code::INVALID_BIRTHDAY;
    if (code == "INVALID_AVATAR") return protocol::code::INVALID_AVATAR;
    if (code == "AVATAR_TOO_LARGE") return protocol::code::AVATAR_TOO_LARGE;
    if (code == "AVATAR_UPLOAD_FAIL") return protocol::code::AVATAR_UPLOAD_FAIL;
    if (code == "PROFILE_UPDATE_FAIL") return protocol::code::PROFILE_UPDATE_FAIL;
    if (code == "GROUP_NOT_FOUND") return protocol::code::GROUP_NOT_FOUND;
    if (code == "BAD_PAYLOAD") return protocol::code::BAD_PAYLOAD;
    if (code.empty()) return protocol::code::INTERNAL_ERROR;
    return code;
}

std::string ChatServer::defaultMessageForCode(const std::string& code) {
    if (code == protocol::code::OK) return "成功";
    if (code == protocol::code::BAD_PAYLOAD) return "请求参数错误";
    if (code == protocol::code::NOT_LOGGED_IN) return "请先登录";
    if (code == protocol::code::ACCOUNT_EXISTS) return "账号已存在";
    if (code == protocol::code::ACCOUNT_NOT_FOUND) return "账号不存在";
    if (code == protocol::code::WRONG_PASSWORD) return "密码错误";
    if (code == protocol::code::DB_CONNECT_FAIL) return "数据库连接失败";
    if (code == protocol::code::NOT_IN_CONVERSATION) return "不在会话中";
    if (code == protocol::code::NOT_IN_GROUP) return "不在群聊中";
    if (code == protocol::code::PEER_NOT_FOUND) return "对方账号不存在";
    if (code == protocol::code::DIRECT_CONVERSATION_FAIL) return "创建私聊会话失败";
    if (code == "PERMISSION_DENIED") return "权限不足";
    if (code == protocol::code::PROFILE_NOT_FOUND) return "用户资料不存在";
    if (code == protocol::code::INVALID_NICKNAME) return "昵称格式不合法";
    if (code == protocol::code::INVALID_SIGNATURE) return "个性签名不合法";
    if (code == protocol::code::INVALID_GENDER) return "性别不合法";
    if (code == protocol::code::INVALID_BIRTHDAY) return "生日格式不合法";
    if (code == protocol::code::INVALID_AVATAR) return "头像格式不合法";
    if (code == protocol::code::AVATAR_TOO_LARGE) return "头像文件过大";
    if (code == protocol::code::AVATAR_UPLOAD_FAIL) return "头像上传失败";
    if (code == protocol::code::PROFILE_UPDATE_FAIL) return "资料更新失败";
    if (code == protocol::code::GROUP_NOT_FOUND) return "群聊不存在";
    if (code == protocol::code::INTERNAL_ERROR) return "服务器内部错误";
    return "请求失败";
}

bool ChatServer::validateChatRequest(int fd, const protocol::ChatReq& req) {
    if (req.content.empty() || static_cast<int>(req.content.size()) > cfg_.maxMessageLen) {
        replyError(fd, chat::MSG_SYS, protocol::code::BAD_PAYLOAD, "消息长度非法");
        return false;
    }
    return true;
}

bool ChatServer::processOnePacket(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    switch (pkt.type) {
        case chat::MSG_REGISTER_REQ:
            return handleRegister(fd, cli, pkt);
        case chat::MSG_LOGIN:
            return handleLogin(fd, cli, pkt);
        case chat::MSG_SYNC_REQ:
            return handleSyncReq(fd, cli, pkt);
        case chat::MSG_HISTORY_REQ:
            return handleHistoryReq(fd, cli, pkt);
        case chat::MSG_FRIEND_ADD_REQ:
            return handleFriendAddReq(fd, cli, pkt);
        case chat::MSG_GROUP_CREATE_REQ:
            return handleGroupCreateReq(fd, cli, pkt);
        case chat::MSG_GROUP_INVITE_REQ:
            return handleGroupInviteReq(fd, cli, pkt);
        case chat::MSG_GROUP_RENAME_REQ:
            return handleGroupRenameReq(fd, cli, pkt);
        case chat::MSG_CHAT:
            return handleChatReq(fd, cli, pkt);
        case chat::MSG_MARK_READ_REQ:
            return handleMarkReadReq(fd, cli, pkt);
        case chat::MSG_PROFILE_GET_REQ:
            return handleProfileGetReq(fd, cli, pkt);
        case chat::MSG_PROFILE_UPDATE_REQ:
            return handleProfileUpdateReq(fd, cli, pkt);
        case chat::MSG_AVATAR_UPLOAD_REQ:
            return handleAvatarUploadReq(fd, cli, pkt);
        case chat::MSG_GROUP_PROFILE_GET_REQ:
            return handleGroupProfileGetReq(fd, cli, pkt);
        case chat::MSG_HEARTBEAT:
            queuePacket(fd, chat::MSG_HEARTBEAT_ACK, "{}");
            return true;
        case chat::MSG_LOGOUT:
            return handleLogoutReq(fd, cli, pkt);
        default:
            Logger::warn("unknown msg type from " + cli.name + " type=" + std::to_string(static_cast<int>(pkt.type)));
            return true;
    }
}

bool ChatServer::handleRegister(int fd, ClientCtx&, const chat::Packet& pkt) {
    protocol::RegisterReq req;
    if (!RequestParser::parseRegister(pkt.payload, req)) {
        Logger::warn("illegal register payload from fd=" + std::to_string(fd) +
                     " payload=" + payloadPreview(pkt.payload));
        if (cfg_.legacyAuthResponse) {
            queuePacket(fd, chat::MSG_REGISTER_RESP, "REGISTER_FAIL");
        } else {
            replyError(fd,
                       chat::MSG_REGISTER_RESP,
                       protocol::code::BAD_PAYLOAD,
                       defaultMessageForCode(protocol::code::BAD_PAYLOAD));
        }
        return true;
    }

    std::string reason;
    if (authService_.registerUser(req.account, req.password, req.nickname, reason)) {
        if (cfg_.legacyAuthResponse) {
            queuePacket(fd, chat::MSG_REGISTER_RESP, "REGISTER_OK");
        } else {
            replyOk(fd, chat::MSG_REGISTER_RESP, "{}");
        }
        return true;
    }

    if (cfg_.legacyAuthResponse) {
        queuePacket(fd, chat::MSG_REGISTER_RESP, reason.empty() ? "REGISTER_FAIL" : reason);
    } else {
        const std::string code = mapRepoCode(reason);
        replyError(fd, chat::MSG_REGISTER_RESP, code, defaultMessageForCode(code));
    }
    return true;
}

bool ChatServer::handleLogin(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    protocol::LoginReq req;
    if (!RequestParser::parseLogin(pkt.payload, req)) {
        Logger::warn("illegal login payload from fd=" + std::to_string(fd) +
                     " payload=" + payloadPreview(pkt.payload));
        if (cfg_.legacyAuthResponse) {
            queuePacket(fd, chat::MSG_LOGIN_ERROR, "登录请求格式错误。");
        } else {
            const std::string code = protocol::code::BAD_PAYLOAD;
            replyError(fd, chat::MSG_LOGIN_ERROR, code, defaultMessageForCode(code));
        }
        return true;
    }

    LoginProfile profile;
    std::string reason;
    uint64_t userId = 0;
    if (!authService_.login(req.account, req.password, userId, profile, reason)) {
        Logger::warn("login failed account=" + req.account + " reason=" + reason);
        if (cfg_.legacyAuthResponse) {
            queuePacket(fd, chat::MSG_LOGIN_ERROR, defaultMessageForCode(mapRepoCode(reason)));
        } else {
            const std::string code = mapRepoCode(reason);
            replyError(fd, chat::MSG_LOGIN_ERROR, code, defaultMessageForCode(code));
        }
        return true;
    }

    if (cfg_.singleLogin) {
        kickIfDuplicateLogin(userId, fd);
    }

    cli.loggedIn = true;
    cli.userId = userId;
    cli.account = req.account;
    cli.name = profile.nickname;
    onlineFdByUserId_[userId] = fd;

    if (cfg_.legacyAuthResponse) {
        queuePacket(fd, chat::MSG_LOGIN_OK, ResponseBuilder::loginOkPayload(profile));
    } else {
        replyOk(fd, chat::MSG_LOGIN_OK, ResponseBuilder::loginOkPayload(profile));
    }
    Logger::info(cli.name + " online");
    notifyFriendsPresence(userId, "online", unixNow());
    return true;
}

bool ChatServer::handleSyncReq(int fd, ClientCtx& cli, const chat::Packet&) {
    if (!requireLogin(fd, cli, chat::MSG_SYNC_RESP)) return true;

    std::string outJson;
    std::string reason;
    if (!conversationService_.fetchBootstrap(cli.userId, outJson, reason)) {
        replyError(fd, chat::MSG_SYNC_RESP, mapRepoCode(reason), "同步失败");
        return true;
    }
    replyOk(fd, chat::MSG_SYNC_RESP, outJson);
    return true;
}

bool ChatServer::handleHistoryReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_HISTORY_RESP)) return true;

    protocol::HistoryReq req;
    if (!RequestParser::parseHistory(pkt.payload, req)) {
        Logger::warn("illegal history payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_HISTORY_RESP, protocol::code::BAD_PAYLOAD, "历史请求参数错误");
        return true;
    }
    if (req.limit > cfg_.maxHistoryLimit) req.limit = cfg_.maxHistoryLimit;

    std::string outJson;
    std::string reason;
    if (!messageService_.fetchHistory(cli.userId, req.conversationId, req.beforeMessageId, req.limit, outJson, reason)) {
        replyError(fd, chat::MSG_HISTORY_RESP, mapRepoCode(reason), "拉取历史失败");
        return true;
    }
    replyOk(fd, chat::MSG_HISTORY_RESP, outJson);
    return true;
}

bool ChatServer::handleFriendAddReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_FRIEND_ADD_RESP)) return true;

    protocol::FriendAddReq req;
    if (!RequestParser::parseFriendAdd(pkt.payload, req)) {
        Logger::warn("illegal friend_add payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_FRIEND_ADD_RESP, protocol::code::BAD_PAYLOAD, "好友账号不能为空");
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!friendService_.addFriendByAccount(cli.userId, req.friendAccount, outJson, reason)) {
        replyError(fd, chat::MSG_FRIEND_ADD_RESP, mapRepoCode(reason), "添加好友失败");
        return true;
    }

    replyOk(fd, chat::MSG_FRIEND_ADD_RESP, outJson);
    const uint64_t conversationId = extractConversationId(outJson);
    const uint64_t friendUserId = extractUnsignedField(outJson, "friend_user_id");
    if (conversationId != 0) {
        pushUnreadChanged(cli.userId, conversationId);
        if (friendUserId != 0) {
            pushUnreadChanged(friendUserId, conversationId);
        }
    }
    pushEvent(cli.userId, "friend_added", outJson);
    if (friendUserId != 0) {
        pushEvent(friendUserId, "friend_added", outJson);
    }
    return true;
}

bool ChatServer::handleGroupCreateReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_GROUP_CREATE_RESP)) return true;

    protocol::GroupCreateReq req;
    if (!RequestParser::parseGroupCreate(pkt.payload, req)) {
        Logger::warn("illegal group_create payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_GROUP_CREATE_RESP, protocol::code::BAD_PAYLOAD, "建群参数错误");
        return true;
    }
    if (static_cast<int>(req.memberAccounts.size()) > cfg_.maxInviteMembers) {
        replyError(fd, chat::MSG_GROUP_CREATE_RESP, protocol::code::BAD_PAYLOAD, "邀请成员过多");
        return true;
    }

    std::string outJson;
    std::string reason;
    std::vector<uint64_t> affectedUserIds;
    if (!friendService_.createGroup(cli.userId, req.groupName, req.memberAccounts, outJson, reason, &affectedUserIds)) {
        replyError(fd, chat::MSG_GROUP_CREATE_RESP, mapRepoCode(reason), "创建群聊失败");
        return true;
    }

    replyOk(fd, chat::MSG_GROUP_CREATE_RESP, outJson);
    const uint64_t conversationId = extractConversationId(outJson);
    std::set<uint64_t> notifyUsers(affectedUserIds.begin(), affectedUserIds.end());
    notifyUsers.insert(cli.userId);
    for (uint64_t uid : notifyUsers) {
        pushEvent(uid, "group_member_joined", outJson);
        pushEvent(uid, "conversation_updated", outJson);
        if (conversationId != 0) {
            pushUnreadChanged(uid, conversationId);
        }
    }
    return true;
}

bool ChatServer::handleGroupInviteReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_GROUP_INVITE_RESP)) return true;

    protocol::GroupInviteReq req;
    if (!RequestParser::parseGroupInvite(pkt.payload, req)) {
        Logger::warn("illegal group_invite payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_GROUP_INVITE_RESP, protocol::code::BAD_PAYLOAD, "邀请参数错误");
        return true;
    }
    if (static_cast<int>(req.memberAccounts.size()) > cfg_.maxInviteMembers) {
        replyError(fd, chat::MSG_GROUP_INVITE_RESP, protocol::code::BAD_PAYLOAD, "邀请成员过多");
        return true;
    }

    std::string outJson;
    std::string reason;
    std::vector<uint64_t> affectedUserIds;
    if (!friendService_.inviteGroupMembers(cli.userId,
                                           req.conversationId,
                                           req.memberAccounts,
                                           outJson,
                                           reason,
                                           &affectedUserIds)) {
        replyError(fd, chat::MSG_GROUP_INVITE_RESP, mapRepoCode(reason), "邀请成员失败");
        return true;
    }

    replyOk(fd, chat::MSG_GROUP_INVITE_RESP, outJson);
    std::set<uint64_t> notifyUsers(affectedUserIds.begin(), affectedUserIds.end());
    notifyUsers.insert(cli.userId);
    for (uint64_t uid : notifyUsers) {
        pushEvent(uid, "group_member_joined", outJson);
        pushEvent(uid, "group_member_added", outJson);
        pushEvent(uid, "conversation_updated", outJson);
    }
    const uint64_t conversationId = req.conversationId;
    if (conversationId != 0) {
        for (uint64_t uid : notifyUsers) {
            pushUnreadChanged(uid, conversationId);
        }
    }
    return true;
}

bool ChatServer::handleGroupRenameReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_GROUP_RENAME_RESP)) return true;

    protocol::GroupRenameReq req;
    if (!RequestParser::parseGroupRename(pkt.payload, req)) {
        Logger::warn("illegal group_rename payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_GROUP_RENAME_RESP, protocol::code::BAD_PAYLOAD, "群改名参数错误");
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!conversationService_.renameGroupTitle(cli.userId, req.conversationId, req.title, outJson, reason)) {
        replyError(fd, chat::MSG_GROUP_RENAME_RESP, mapRepoCode(reason), "群改名失败");
        return true;
    }

    replyOk(fd, chat::MSG_GROUP_RENAME_RESP, outJson);
    pushEvent(cli.userId, "conversation_updated", outJson);
    return true;
}

bool ChatServer::handleChatReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_SYS)) return true;

    protocol::ChatReq req;
    if (!RequestParser::parseChat(pkt.payload, req)) {
        Logger::warn("illegal chat payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        queuePacket(fd, chat::MSG_SYS, ResponseBuilder::err(protocol::code::BAD_PAYLOAD, "聊天参数错误"));
        return true;
    }
    if (!validateChatRequest(fd, req)) return true;

    if (req.kind == protocol::ChatKind::Direct) {
        ChatEventResult event;
        std::string reason;
        if (!messageService_.sendDirectMessage(cli.userId, req.peerAccount, req.content, event, reason)) {
            queuePacket(fd, chat::MSG_SYS, ResponseBuilder::err(mapRepoCode(reason), "发送失败"));
            return true;
        }

        for (uint64_t uid : event.receiverUserIds) {
            pushToUser(uid, chat::MSG_CHAT_EVENT, event.eventJson);
            pushUnreadChanged(uid, event.conversationId);
        }
        return true;
    }

    ChatEventResult event;
    std::string reason;
    if (!messageService_.sendGroupMessage(cli.userId, req.conversationId, req.content, event, reason)) {
        queuePacket(fd, chat::MSG_SYS, ResponseBuilder::err(mapRepoCode(reason), "发送失败"));
        return true;
    }

    for (uint64_t uid : event.receiverUserIds) {
        pushToUser(uid, chat::MSG_CHAT_EVENT, event.eventJson);
        pushUnreadChanged(uid, event.conversationId);
    }
    return true;
}

bool ChatServer::handleMarkReadReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_MARK_READ_RESP)) return true;

    protocol::MarkReadReq req;
    if (!RequestParser::parseMarkRead(pkt.payload, req)) {
        Logger::warn("illegal mark_read payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd, chat::MSG_MARK_READ_RESP, protocol::code::BAD_PAYLOAD, "会话ID错误");
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!conversationService_.markConversationRead(cli.userId, req.conversationId, outJson, reason)) {
        replyError(fd, chat::MSG_MARK_READ_RESP, mapRepoCode(reason), "标记已读失败");
        return true;
    }

    replyOk(fd, chat::MSG_MARK_READ_RESP, outJson);
    pushUnreadChanged(cli.userId, req.conversationId);
    return true;
}

bool ChatServer::handleProfileGetReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_PROFILE_GET_RESP)) return true;

    protocol::ProfileGetReq req;
    if (!RequestParser::parseProfileGet(pkt.payload, req)) {
        Logger::warn("illegal profile_get payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd,
                   chat::MSG_PROFILE_GET_RESP,
                   protocol::code::BAD_PAYLOAD,
                   defaultMessageForCode(protocol::code::BAD_PAYLOAD));
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!profileService_.getProfile(cli.userId, outJson, reason)) {
        const std::string code = mapRepoCode(reason);
        replyError(fd, chat::MSG_PROFILE_GET_RESP, code, defaultMessageForCode(code));
        return true;
    }

    replyOk(fd, chat::MSG_PROFILE_GET_RESP, outJson);
    return true;
}

bool ChatServer::handleProfileUpdateReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_PROFILE_UPDATE_RESP)) return true;

    protocol::ProfileUpdateReq req;
    if (!RequestParser::parseProfileUpdate(pkt.payload, req)) {
        Logger::warn("illegal profile_update payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd,
                   chat::MSG_PROFILE_UPDATE_RESP,
                   protocol::code::BAD_PAYLOAD,
                   defaultMessageForCode(protocol::code::BAD_PAYLOAD));
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!profileService_.updateProfile(cli.userId, req, outJson, reason)) {
        const std::string code = mapRepoCode(reason);
        replyError(fd, chat::MSG_PROFILE_UPDATE_RESP, code, defaultMessageForCode(code));
        return true;
    }

    replyOk(fd, chat::MSG_PROFILE_UPDATE_RESP, outJson);

    // profile_updated 事件 data 为完整资料对象，先推送给该用户其他在线端。
    pushToUserOtherSessions(
        cli.userId,
        fd,
        chat::MSG_PROFILE_EVENT,
        ResponseBuilder::event("profile_updated", outJson));

    // 同步推送给在线好友，保证联系人资料卡实时刷新。
    std::vector<uint64_t> friendIds;
    if (friendService_.queryFriendIds(cli.userId, friendIds, reason)) {
        const std::string eventPayload = ResponseBuilder::event("profile_updated", outJson);
        for (uint64_t fid : friendIds) {
            pushToUser(fid, chat::MSG_PROFILE_EVENT, eventPayload);
        }
    }
    return true;
}

bool ChatServer::handleAvatarUploadReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_AVATAR_UPLOAD_RESP)) return true;

    protocol::AvatarUploadReq req;
    if (!RequestParser::parseAvatarUpload(pkt.payload, req)) {
        Logger::warn("illegal avatar_upload payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd,
                   chat::MSG_AVATAR_UPLOAD_RESP,
                   protocol::code::BAD_PAYLOAD,
                   defaultMessageForCode(protocol::code::BAD_PAYLOAD));
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!profileService_.uploadAvatar(cli.userId, req, outJson, reason)) {
        const std::string code = mapRepoCode(reason);
        replyError(fd, chat::MSG_AVATAR_UPLOAD_RESP, code, defaultMessageForCode(code));
        return true;
    }

    replyOk(fd, chat::MSG_AVATAR_UPLOAD_RESP, outJson);
    return true;
}

bool ChatServer::handleGroupProfileGetReq(int fd, ClientCtx& cli, const chat::Packet& pkt) {
    if (!requireLogin(fd, cli, chat::MSG_GROUP_PROFILE_GET_RESP)) return true;

    protocol::GroupProfileGetReq req;
    if (!RequestParser::parseGroupProfileGet(pkt.payload, req)) {
        Logger::warn("illegal group_profile_get payload from " + cli.name +
                     " payload=" + payloadPreview(pkt.payload));
        replyError(fd,
                   chat::MSG_GROUP_PROFILE_GET_RESP,
                   protocol::code::BAD_PAYLOAD,
                   defaultMessageForCode(protocol::code::BAD_PAYLOAD));
        return true;
    }

    std::string outJson;
    std::string reason;
    if (!profileService_.getGroupProfile(cli.userId, req.conversationId, outJson, reason)) {
        const std::string code = mapRepoCode(reason);
        replyError(fd, chat::MSG_GROUP_PROFILE_GET_RESP, code, defaultMessageForCode(code));
        return true;
    }

    replyOk(fd, chat::MSG_GROUP_PROFILE_GET_RESP, outJson);
    return true;
}

bool ChatServer::handleLogoutReq(int fd, ClientCtx& cli, const chat::Packet&) {
    closeClient(fd, cli.name + " logout", true);
    return false;
}
