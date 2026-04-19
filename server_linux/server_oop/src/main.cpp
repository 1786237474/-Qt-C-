#include <string>

#include <sodium.h>

#include "chat_server.h"
#include "logger.h"
#include "auth_repository.h"
#include "conversation_repository.h"
#include "friendship_repository.h"
#include "message_repository.h"
#include "profile_repository.h"
#include "auth_service.h"
#include "conversation_service.h"
#include "friend_service.h"
#include "message_service.h"
#include "profile_service.h"
#include "user_repository.h"

int main() {
    if (sodium_init() < 0) {
        Logger::error("sodium init failed");
        return 1;
    }

    UserRepository::MysqlConfig cfg;
    cfg.host = "127.0.0.1";
    cfg.port = 3306;
    cfg.user = "remote";
    cfg.password = "123";
    cfg.db = "test";

    if (!cfg.password || std::string(cfg.password).empty()) {
        Logger::error("CHAT_DB_PASSWORD is required and cannot be empty");
        return 1;
    }

    ChatServer::RuntimeConfig runtime;
    runtime.port = 8080;
    runtime.backlog = 64;
    runtime.singleLogin = true;
    runtime.maxOutbufBytes = 1024 * 1024;
    runtime.heartbeatTimeoutSec = 120;
    runtime.selectTimeoutSec = 1;
    runtime.maxRequestsPerSec = 200;
    runtime.maxMessageLen = 2000;
    runtime.maxInviteMembers = 50;
    runtime.maxHistoryLimit = 100;
    runtime.logLevel = "INFO";
    runtime.legacyAuthResponse = false;

    Logger::setLevel(runtime.logLevel);

    UserRepository repo(cfg);
    std::string schemaReason;
    if (!repo.initSchema(schemaReason)) {
        Logger::error("init schema failed: " + schemaReason);
        return 1;
    }

    AuthRepository authRepo(cfg);
    ConversationRepository conversationRepo(cfg);
    FriendshipRepository friendshipRepo(cfg);
    MessageRepository messageRepo(cfg);
    ProfileRepository profileRepo(cfg);

    AuthService authService(authRepo);
    ConversationService conversationService(conversationRepo);
    FriendService friendService(repo, friendshipRepo);
    MessageService messageService(messageRepo);
    ProfileService profileService(profileRepo);

    ChatServer server(authService,
                      conversationService,
                      friendService,
                      messageService,
                      profileService,
                      runtime);

    if (!server.init()) {
        return 1;
    }

    server.run();
    return 0;
}
