#pragma once

#include <QString>
#include <QStringList>

#include "packet.h"

class QTcpSocket;

namespace clientproto {

// Current wire protocol uses delimiter strings. Keep request structs so we can
// switch to JSON encoding in one place in the future.
struct LoginReq {
    QString account;
    QString password;
};

struct RegisterReq {
    QString account;
    QString password;
    QString nickname;
};

struct HistoryReq {
    QString conversationId;
    QString beforeMessageId;
    int limit = 30;
};

struct GroupCreateReq {
    QString groupName;
    QStringList accounts;
};

struct GroupInviteReq {
    QString conversationId;
    QStringList accounts;
};

struct GroupRenameReq {
    QString conversationId;
    QString title;
};

struct FriendAddReq {
    QString friendAccount;
};

struct MarkReadReq {
    QString conversationId;
};

struct ProfileGetReq {};

struct ProfileUpdateReq {
    QString nickname;
    QString signature;
    QString avatarUrl;
    QString gender;
    QString birthday;
    QString country;
    QString province;
    QString city;
};

struct GroupProfileGetReq {
    QString conversationId;
};

struct AvatarUploadReq {
    QString fileName;
    QString mimeType;
    QString contentBase64;
};

struct AttachmentUploadReq {
    QString msgType;
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString contentBase64;
};

struct ChatDirectReq {
    QString peerAccount;
    QString content;
    QString msgType = QStringLiteral("text");
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString fileUrl;
    QString thumbUrl;
};

struct ChatGroupReq {
    QString conversationId;
    QString content;
    QString msgType = QStringLiteral("text");
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString fileUrl;
    QString thumbUrl;
};

struct EmptyReq {};

QString buildPayload(const LoginReq &req);
QString buildPayload(const RegisterReq &req);
QString buildPayload(const HistoryReq &req);
QString buildPayload(const GroupCreateReq &req);
QString buildPayload(const GroupInviteReq &req);
QString buildPayload(const GroupRenameReq &req);
QString buildPayload(const FriendAddReq &req);
QString buildPayload(const MarkReadReq &req);
QString buildPayload(const ProfileGetReq &req);
QString buildPayload(const ProfileUpdateReq &req);
QString buildPayload(const GroupProfileGetReq &req);
QString buildPayload(const AvatarUploadReq &req);
QString buildPayload(const AttachmentUploadReq &req);
QString buildPayload(const ChatDirectReq &req);
QString buildPayload(const ChatGroupReq &req);
QString buildPayload(const EmptyReq &req);

bool sendPacket(QTcpSocket *socket, chat::MsgType type, const QString &payload = QString());

} // namespace clientproto
