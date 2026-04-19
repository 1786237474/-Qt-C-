#pragma once

#include <sys/select.h>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "packet.h"
#include "protocol_types.h"
#include "auth_service.h"
#include "conversation_service.h"
#include "friend_service.h"
#include "message_service.h"
#include "profile_service.h"

class ChatServer {
public:
    struct RuntimeConfig {
        int port = 8080;
        int backlog = 64;
        bool singleLogin = true;
        size_t maxOutbufBytes = 1024 * 1024;
        int heartbeatTimeoutSec = 120;
        int selectTimeoutSec = 1;
        int maxRequestsPerSec = 200;
        int maxMessageLen = 2000;
        int maxInviteMembers = 50;
        int maxHistoryLimit = 100;
        std::string logLevel = "INFO";
        bool legacyAuthResponse = false;
    };

    ChatServer(AuthService& authService,
               ConversationService& conversationService,
               FriendService& friendService,
               MessageService& messageService,
               ProfileService& profileService);
    ChatServer(AuthService& authService,
               ConversationService& conversationService,
               FriendService& friendService,
               MessageService& messageService,
               ProfileService& profileService,
               RuntimeConfig cfg);
    ~ChatServer();

    bool init();
    void run();

private:
    struct ClientCtx {
        std::string name = "anonymous";
        std::string account;
        uint64_t userId = 0;
        std::vector<char> inbuf;
        std::vector<char> outbuf;
        bool loggedIn = false;
        std::chrono::steady_clock::time_point lastActiveAt = std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point rateWindowBegin = std::chrono::steady_clock::now();
        int requestsInWindow = 0;
    };

    int listenFd_ = -1;
    RuntimeConfig cfg_;
    AuthService& authService_;
    ConversationService& conversationService_;
    FriendService& friendService_;
    MessageService& messageService_;
    ProfileService& profileService_;
    std::unordered_map<int, ClientCtx> clients_;
    std::unordered_map<uint64_t, int> onlineFdByUserId_;

    static constexpr int kRecvBuf = 4096;

    static bool setNonBlocking(int fd);
    bool queuePacket(int fd, chat::MsgType type, const std::string& payload);
    bool flushOutbuf(int fd, ClientCtx& cli);
    static bool recvIntoBuffer(int fd, std::vector<char>& inbuf);

    void closeClient(int fd, const std::string& reason, bool broadcastIfLoggedIn);
    void broadcast(int senderFd, chat::MsgType type, const std::string& msg);

    void handleAccept();
    void handleReadableClient(int fd);
    void handleWritableClient(int fd);
    void cleanupIdleClients();
    bool processOnePacket(int fd, ClientCtx& cli, const chat::Packet& pkt);

    bool handleRegister(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleLogin(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleSyncReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleHistoryReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleFriendAddReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleGroupCreateReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleGroupInviteReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleGroupRenameReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleChatReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleMarkReadReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleProfileGetReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleProfileUpdateReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleAvatarUploadReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleGroupProfileGetReq(int fd, ClientCtx& cli, const chat::Packet& pkt);
    bool handleLogoutReq(int fd, ClientCtx& cli, const chat::Packet& pkt);

    bool requireLogin(int fd, const ClientCtx& cli, chat::MsgType type);
    bool replyOk(int fd, chat::MsgType type, const std::string& dataJson);
    bool replyError(int fd, chat::MsgType type, const std::string& code, const std::string& message);
    void kickIfDuplicateLogin(uint64_t userId, int newFd);

    void pushToUser(uint64_t userId, chat::MsgType type, const std::string& payload);
    void pushToUserOtherSessions(uint64_t userId,
                                 int excludeFd,
                                 chat::MsgType type,
                                 const std::string& payload);
    void pushUnreadChanged(uint64_t userId, uint64_t conversationId);
    void pushEvent(uint64_t userId, const std::string& event, const std::string& dataJson);
    void notifyFriendsPresence(uint64_t userId, const std::string& status, uint64_t lastSeen);
    bool allowRequestRate(ClientCtx& cli);
    bool validateChatRequest(int fd, const protocol::ChatReq& req);
    static std::string defaultMessageForCode(const std::string& code);

    static std::string mapRepoCode(const std::string& code);
};
