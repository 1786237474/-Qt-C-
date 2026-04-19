#pragma once

#include <QJsonObject>
#include <QString>

namespace model {

enum class ConversationType {
    Direct,
    Group
};

struct FriendItem {
    QString account;
    QString nickname;
    QString avatar;
    QString signature;
    QString gender;
    QString birthday;
    QString country;
    QString province;
    QString city;
};

struct ConversationItem {
    QString conversationId;
    ConversationType type = ConversationType::Direct;
    QString title;
    QString avatar;
    QString peerAccount;
    QString lastSender;
    QString lastContent;
    QString previewText;
    int memberCount = 0;
    QString description;
    QString ownerUserId;
    qint64 createdAt = 0;
    qint64 ts = 0;
    int unread = 0;
};

enum class MessageStatus {
    Sending,
    Sent,
    Failed
};

enum class MessageKind {
    User,
    SystemEvent
};

enum class MessageType {
    Text,
    Image,
    File
};

struct MessageItem {
    QString messageId;
    QString conversationId;
    QString senderId;
    QString senderAccount;
    QString senderNickname;
    QString senderAvatar;
    QString content;
    qint64 ts = 0;
    bool outgoing = false;
    MessageStatus status = MessageStatus::Sent;
    MessageKind kind = MessageKind::User;
    MessageType msgType = MessageType::Text;
    QString imageUrl;
    QString thumbUrl;
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString fileUrl;
    QString localPath;
    QString eventName;
    QString eventText;
};

QString conversationTypeToString(ConversationType type);
ConversationType conversationTypeFromServerValue(const QJsonValue &value);

FriendItem friendFromServer(const QJsonObject &obj);
ConversationItem conversationFromServer(const QJsonObject &obj);
MessageItem messageFromServer(const QJsonObject &obj);
QJsonObject messageToJson(const MessageItem &msg);

} // namespace model
