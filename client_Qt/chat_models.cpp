#include "chat_models.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace {
qint64 readTs(const QJsonObject &obj)
{
    const qint64 ts = obj.value(QStringLiteral("ts")).toVariant().toLongLong();
    if (ts > 0) {
        return ts;
    }
    return obj.value(QStringLiteral("last_ts")).toVariant().toLongLong();
}

QString readStringId(const QJsonObject &obj, const QString &key)
{
    return obj.value(key).toVariant().toString();
}

QJsonObject parseContentAsObject(const QString &content)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(content.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return QJsonObject();
    }
    return doc.object();
}
} // namespace

namespace model {

QString conversationTypeToString(ConversationType type)
{
    return type == ConversationType::Group ? QStringLiteral("group") : QStringLiteral("direct");
}

ConversationType conversationTypeFromServerValue(const QJsonValue &value)
{
    if (value.isDouble()) {
        return value.toInt() == 2 ? ConversationType::Group : ConversationType::Direct;
    }

    const QString type = value.toString().trimmed().toLower();
    if (type == QStringLiteral("2") || type == QStringLiteral("group")) {
        return ConversationType::Group;
    }
    return ConversationType::Direct;
}

FriendItem friendFromServer(const QJsonObject &obj)
{
    FriendItem out;
    out.account = obj.value(QStringLiteral("account")).toString();
    out.nickname = obj.value(QStringLiteral("nickname")).toString(out.account);
    out.avatar = obj.value(QStringLiteral("avatar_url")).toString(obj.value(QStringLiteral("avatar")).toString());
    out.signature = obj.value(QStringLiteral("signature")).toString();
    out.gender = obj.value(QStringLiteral("gender")).toString(QStringLiteral("unknown"));
    out.birthday = obj.value(QStringLiteral("birthday")).toString();
    out.country = obj.value(QStringLiteral("country")).toString();
    out.province = obj.value(QStringLiteral("province")).toString();
    out.city = obj.value(QStringLiteral("city")).toString();
    return out;
}

ConversationItem conversationFromServer(const QJsonObject &obj)
{
    ConversationItem out;
    out.conversationId = readStringId(obj, QStringLiteral("conversation_id"));
    out.type = conversationTypeFromServerValue(obj.value(QStringLiteral("type")));
    out.title = obj.value(QStringLiteral("title")).toString(out.conversationId);
    out.avatar = obj.value(QStringLiteral("avatar_url")).toString(obj.value(QStringLiteral("avatar")).toString());
    out.peerAccount = obj.value(QStringLiteral("peer_account")).toString();
    out.lastSender = obj.value(QStringLiteral("last_sender")).toString();
    out.lastContent = obj.value(QStringLiteral("last_content")).toString();
    out.previewText = obj.value(QStringLiteral("preview_text")).toString();

    const QJsonObject lastObj = parseContentAsObject(out.lastContent);
    if (!lastObj.isEmpty()) {
        const QString msgType = lastObj.value(QStringLiteral("msg_type")).toString().trimmed().toLower();
        if (msgType == QStringLiteral("image")) {
            out.lastContent = QStringLiteral("[图片]");
            out.previewText.clear();
        } else if (msgType == QStringLiteral("file")) {
            out.lastContent = QStringLiteral("[文件]");
            out.previewText.clear();
        }
    }

    out.memberCount = obj.value(QStringLiteral("member_count")).toInt();
    out.description = obj.value(QStringLiteral("description")).toString();
    out.ownerUserId = obj.value(QStringLiteral("owner_user_id")).toVariant().toString();
    out.createdAt = obj.value(QStringLiteral("created_at")).toVariant().toLongLong();
    if (out.lastContent.isEmpty()) {
        out.lastContent = obj.value(QStringLiteral("last_msg")).toString();
    }
    out.ts = readTs(obj);
    if (out.ts <= 0) {
        out.ts = QDateTime::currentSecsSinceEpoch();
    }
    out.unread = obj.value(QStringLiteral("unread")).toInt(0);
    return out;
}

MessageItem messageFromServer(const QJsonObject &obj)
{
    MessageItem out;
    out.messageId = readStringId(obj, QStringLiteral("message_id"));
    out.conversationId = readStringId(obj, QStringLiteral("conversation_id"));
    out.senderId = readStringId(obj, QStringLiteral("sender_id"));
    if (out.senderId.isEmpty()) {
        out.senderId = readStringId(obj, QStringLiteral("sender_user_id"));
    }
    out.senderAccount = obj.value(QStringLiteral("sender_account")).toString();
    out.senderNickname = obj.value(QStringLiteral("sender_nickname")).toString(out.senderAccount);
    out.senderAvatar = obj.value(QStringLiteral("sender_avatar")).toString();
    if (out.senderAvatar.isEmpty()) {
        out.senderAvatar = obj.value(QStringLiteral("sender_avatar_url")).toString();
    }
    if (out.senderAvatar.isEmpty()) {
        out.senderAvatar = obj.value(QStringLiteral("avatar_url")).toString();
    }

    const QString topMsgType = obj.value(QStringLiteral("msg_type")).toString().trimmed().toLower();
    if (topMsgType == QStringLiteral("image") || topMsgType == QStringLiteral("file")) {
        out.msgType = (topMsgType == QStringLiteral("image")) ? MessageType::Image : MessageType::File;
        out.fileName = obj.value(QStringLiteral("file_name")).toString();
        out.fileSize = obj.value(QStringLiteral("file_size")).toVariant().toLongLong();
        out.mimeType = obj.value(QStringLiteral("mime_type")).toString();
        const QString fileUrl = obj.value(QStringLiteral("file_url")).toString(obj.value(QStringLiteral("url")).toString());
        const QString thumb = obj.value(QStringLiteral("thumb_url")).toString(fileUrl);

        QJsonObject contentObj;
        contentObj.insert(QStringLiteral("msg_type"), topMsgType);
        contentObj.insert(QStringLiteral("url"), fileUrl);
        contentObj.insert(QStringLiteral("thumb_url"), thumb);
        contentObj.insert(QStringLiteral("file_name"), out.fileName);
        contentObj.insert(QStringLiteral("file_size"), out.fileSize);
        contentObj.insert(QStringLiteral("mime_type"), out.mimeType);

        out.content = QString::fromUtf8(QJsonDocument(contentObj).toJson(QJsonDocument::Compact));
        if (out.msgType == MessageType::Image) {
            out.imageUrl = fileUrl;
            out.thumbUrl = thumb;
        } else {
            out.fileUrl = fileUrl;
        }
    } else {
    out.content = obj.value(QStringLiteral("content")).toString();
    const QJsonObject contentObj = parseContentAsObject(out.content);
    if (!contentObj.isEmpty()) {
        const QString msgType = contentObj.value(QStringLiteral("msg_type")).toString().trimmed().toLower();
        if (msgType == QStringLiteral("image")) {
            out.msgType = MessageType::Image;
            out.imageUrl = contentObj.value(QStringLiteral("url")).toString();
            out.thumbUrl = contentObj.value(QStringLiteral("thumb_url")).toString(out.imageUrl);
            out.fileName = contentObj.value(QStringLiteral("file_name")).toString();
            out.fileSize = contentObj.value(QStringLiteral("file_size")).toVariant().toLongLong();
            out.mimeType = contentObj.value(QStringLiteral("mime_type")).toString();
            out.localPath = contentObj.value(QStringLiteral("local_path")).toString();
        } else if (msgType == QStringLiteral("file")) {
            out.msgType = MessageType::File;
            out.fileUrl = contentObj.value(QStringLiteral("url")).toString();
            out.fileName = contentObj.value(QStringLiteral("file_name")).toString();
            out.fileSize = contentObj.value(QStringLiteral("file_size")).toVariant().toLongLong();
            out.mimeType = contentObj.value(QStringLiteral("mime_type")).toString();
            out.localPath = contentObj.value(QStringLiteral("local_path")).toString();
        }
    }
    }
    out.ts = obj.value(QStringLiteral("ts")).toVariant().toLongLong();
    if (obj.value(QStringLiteral("event_name")).isString()) {
        out.kind = MessageKind::SystemEvent;
        out.eventName = obj.value(QStringLiteral("event_name")).toString();
        out.eventText = obj.value(QStringLiteral("event_text")).toString();
    }
    return out;
}

QJsonObject messageToJson(const MessageItem &msg)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("message_id"), msg.messageId);
    obj.insert(QStringLiteral("conversation_id"), msg.conversationId);
    obj.insert(QStringLiteral("sender_account"), msg.senderAccount);
    obj.insert(QStringLiteral("sender_nickname"), msg.senderNickname);
    obj.insert(QStringLiteral("sender_avatar"), msg.senderAvatar);
    if (msg.msgType == MessageType::Image || msg.msgType == MessageType::File) {
        QJsonObject payload;
        payload.insert(QStringLiteral("msg_type"), msg.msgType == MessageType::Image ? QStringLiteral("image") : QStringLiteral("file"));
        payload.insert(QStringLiteral("file_name"), msg.fileName);
        payload.insert(QStringLiteral("file_size"), msg.fileSize);
        payload.insert(QStringLiteral("mime_type"), msg.mimeType);
        payload.insert(QStringLiteral("local_path"), msg.localPath);
        if (msg.msgType == MessageType::Image) {
            payload.insert(QStringLiteral("url"), msg.imageUrl);
            payload.insert(QStringLiteral("thumb_url"), msg.thumbUrl);
        } else {
            payload.insert(QStringLiteral("url"), msg.fileUrl);
        }
        obj.insert(QStringLiteral("content"), QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact)));
    } else {
        obj.insert(QStringLiteral("content"), msg.content);
    }
    obj.insert(QStringLiteral("ts"), msg.ts);
    if (msg.kind == MessageKind::SystemEvent) {
        obj.insert(QStringLiteral("event_name"), msg.eventName);
        obj.insert(QStringLiteral("event_text"), msg.eventText);
    }
    return obj;
}

} // namespace model
