#pragma once

#include <mysql/mysql.h>

#include <cstdint>
#include <string>
#include <vector>

struct LoginProfile {
    uint64_t userId = 0;
    std::string account;
    std::string nickname;
    std::string signature;
    std::string avatar;
    std::string avatarUrl;
    std::string gender;
    std::string birthday;
    std::string country;
    std::string province;
    std::string city;
};

struct ChatEventResult {
    uint64_t conversationId = 0;
    uint64_t messageId = 0;
    std::vector<uint64_t> receiverUserIds;
    std::string eventJson;
};

class UserRepository {
public:
    enum class GroupRole : int {
        MEMBER = 1,
        ADMIN = 2,
        OWNER = 3
    };

    struct MysqlConfig {
        const char* host = "127.0.0.1";
        unsigned int port = 3306;
        const char* user = "remote";
        const char* password = "";
        const char* db = "test";
        const char* table = "users";
    };

    UserRepository();
    explicit UserRepository(MysqlConfig cfg);

    bool registerUser(const std::string& account,
                      const std::string& password,
                      const std::string& nickname,
                      std::string& reason) const;

    bool login(const std::string& account,
               const std::string& password,
               uint64_t& userId,
               LoginProfile& profile,
               std::string& reason) const;

    bool initSchema(std::string& reason) const;

    bool fetchBootstrap(uint64_t userId,
                        std::string& outJson,
                        std::string& reason) const;

    bool fetchHistory(uint64_t userId,
                      uint64_t conversationId,
                      uint64_t beforeMessageId,
                      int limit,
                      std::string& outJson,
                      std::string& reason) const;

    bool addFriendByAccount(uint64_t userId,
                            const std::string& friendAccount,
                            std::string& outJson,
                            std::string& reason) const;

    bool createGroup(uint64_t ownerUserId,
                     const std::string& groupName,
                     const std::vector<std::string>& memberAccounts,
                     std::string& outJson,
                     std::string& reason,
                     std::vector<uint64_t>* affectedUserIds = nullptr) const;

    bool inviteGroupMembers(uint64_t operatorUserId,
                            uint64_t conversationId,
                            const std::vector<std::string>& memberAccounts,
                            std::string& outJson,
                            std::string& reason,
                            std::vector<uint64_t>* affectedUserIds = nullptr) const;

    bool markConversationRead(uint64_t userId,
                              uint64_t conversationId,
                              std::string& outJson,
                              std::string& reason) const;

    bool sendDirectMessage(uint64_t senderUserId,
                           const std::string& peerAccount,
                           const std::string& content,
                           ChatEventResult& result,
                           std::string& reason) const;

    bool sendGroupMessage(uint64_t senderUserId,
                          uint64_t conversationId,
                          const std::string& content,
                          ChatEventResult& result,
                          std::string& reason) const;

    bool queryConversationUnread(uint64_t userId,
                                 uint64_t conversationId,
                                 uint32_t& unread,
                                 std::string& reason) const;

    bool queryFriendIds(uint64_t userId,
                        std::vector<uint64_t>& friendIds,
                        std::string& reason) const;

    bool renameGroupTitle(uint64_t operatorUserId,
                          uint64_t conversationId,
                          const std::string& newTitle,
                          std::string& outJson,
                          std::string& reason) const;

private:
    MysqlConfig cfg_;

    MYSQL* openMysql() const;
    bool escapeMysql(MYSQL* conn, const std::string& in, std::string& out) const;

    bool queryUserByAccount(MYSQL* conn,
                            const std::string& account,
                            uint64_t& userId,
                            std::string& nickname,
                            std::string& signature,
                            std::string& avatar) const;

    bool queryUserById(MYSQL* conn,
                       uint64_t userId,
                       std::string& account,
                       std::string& nickname,
                       std::string& signature,
                       std::string& avatar) const;

    bool ensureDirectConversation(MYSQL* conn,
                                  uint64_t userA,
                                  uint64_t userB,
                                  uint64_t& conversationId) const;

    bool isConversationMember(MYSQL* conn,
                              uint64_t conversationId,
                              uint64_t userId,
                              bool& isMember) const;

    bool queryConversationRole(MYSQL* conn,
                               uint64_t conversationId,
                               uint64_t userId,
                               int& role) const;

    bool upsertConversationMember(MYSQL* conn,
                                  uint64_t conversationId,
                                  uint64_t userId) const;

    bool insertMessage(MYSQL* conn,
                       uint64_t conversationId,
                       uint64_t senderUserId,
                       const std::string& content,
                       uint64_t& messageId,
                       uint64_t& createdAt) const;

    bool updateUnreadOnMessage(MYSQL* conn,
                               uint64_t conversationId,
                               uint64_t senderUserId,
                               std::vector<uint64_t>& receivers) const;

    bool queryConversationMembers(MYSQL* conn,
                                  uint64_t conversationId,
                                  std::vector<uint64_t>& userIds) const;

    bool beginTransaction(MYSQL* conn) const;
    bool commitTransaction(MYSQL* conn) const;
    bool rollbackTransaction(MYSQL* conn) const;

    static std::string jsonEscape(const std::string& s);
    static std::string splitJoinJsonArray(const std::vector<std::string>& items);
    static bool splitTwo(const std::string& payload, char sep, std::string& left, std::string& right);
};
