#include "client_protocol.h"

#include <QAbstractSocket>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>

namespace {
QByteArray toJsonBytes(const QJsonObject &obj)
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QJsonArray toAccountArray(const QStringList &accounts)
{
    QJsonArray arr;
    for (QString account : accounts) {
        account = account.trimmed();
        if (!account.isEmpty()) {
            arr.append(account);
        }
    }
    return arr;
}
} // namespace

namespace clientproto {

QString buildPayload(const LoginReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("account"), req.account.trimmed());
    obj.insert(QStringLiteral("password"), req.password);
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const RegisterReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("account"), req.account.trimmed());
    obj.insert(QStringLiteral("password"), req.password);
    obj.insert(QStringLiteral("nickname"), req.nickname.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const HistoryReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    const qulonglong beforeMessageId = req.beforeMessageId.trimmed().isEmpty()
                                         ? 0
                                         : req.beforeMessageId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    obj.insert(QStringLiteral("before_message_id"), static_cast<qint64>(beforeMessageId));
    obj.insert(QStringLiteral("limit"), req.limit);
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const GroupCreateReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("group_name"), req.groupName.trimmed());
    obj.insert(QStringLiteral("member_accounts"), toAccountArray(req.accounts));
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const GroupInviteReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    obj.insert(QStringLiteral("member_accounts"), toAccountArray(req.accounts));
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const GroupRenameReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    obj.insert(QStringLiteral("title"), req.title.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const FriendAddReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("friend_account"), req.friendAccount.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const MarkReadReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const ProfileGetReq &req)
{
    Q_UNUSED(req);
    return QStringLiteral("{}");
}

QString buildPayload(const ProfileUpdateReq &req)
{
    QJsonObject obj;
    if (!req.nickname.trimmed().isEmpty()) {
        obj.insert(QStringLiteral("nickname"), req.nickname.trimmed());
    }
    obj.insert(QStringLiteral("signature"), req.signature.trimmed());
    obj.insert(QStringLiteral("avatar_url"), req.avatarUrl.trimmed());
    obj.insert(QStringLiteral("gender"), req.gender.trimmed().isEmpty() ? QStringLiteral("unknown") : req.gender.trimmed());
    obj.insert(QStringLiteral("birthday"), req.birthday.trimmed());
    obj.insert(QStringLiteral("country"), req.country.trimmed());
    obj.insert(QStringLiteral("province"), req.province.trimmed());
    obj.insert(QStringLiteral("city"), req.city.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const GroupProfileGetReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const AvatarUploadReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("file_name"), req.fileName.trimmed());
    obj.insert(QStringLiteral("mime_type"), req.mimeType.trimmed());
    obj.insert(QStringLiteral("content_base64"), req.contentBase64);
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const AttachmentUploadReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("msg_type"), req.msgType.trimmed().toLower());
    obj.insert(QStringLiteral("file_name"), req.fileName.trimmed());
    obj.insert(QStringLiteral("file_size"), req.fileSize);
    obj.insert(QStringLiteral("mime_type"), req.mimeType.trimmed());
    obj.insert(QStringLiteral("content_base64"), req.contentBase64);
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const ChatDirectReq &req)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("kind"), QStringLiteral("direct"));
    obj.insert(QStringLiteral("peer_account"), req.peerAccount.trimmed());
    obj.insert(QStringLiteral("content"), req.content);
    obj.insert(QStringLiteral("msg_type"), req.msgType.trimmed().isEmpty() ? QStringLiteral("text") : req.msgType.trimmed().toLower());
    if (!req.fileName.trimmed().isEmpty()) obj.insert(QStringLiteral("file_name"), req.fileName.trimmed());
    if (req.fileSize > 0) obj.insert(QStringLiteral("file_size"), req.fileSize);
    if (!req.mimeType.trimmed().isEmpty()) obj.insert(QStringLiteral("mime_type"), req.mimeType.trimmed());
    if (!req.fileUrl.trimmed().isEmpty()) obj.insert(QStringLiteral("file_url"), req.fileUrl.trimmed());
    if (!req.thumbUrl.trimmed().isEmpty()) obj.insert(QStringLiteral("thumb_url"), req.thumbUrl.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const ChatGroupReq &req)
{
    const qulonglong conversationId = req.conversationId.trimmed().toULongLong();
    QJsonObject obj;
    obj.insert(QStringLiteral("kind"), QStringLiteral("group"));
    obj.insert(QStringLiteral("conversation_id"), static_cast<qint64>(conversationId));
    obj.insert(QStringLiteral("content"), req.content);
    obj.insert(QStringLiteral("msg_type"), req.msgType.trimmed().isEmpty() ? QStringLiteral("text") : req.msgType.trimmed().toLower());
    if (!req.fileName.trimmed().isEmpty()) obj.insert(QStringLiteral("file_name"), req.fileName.trimmed());
    if (req.fileSize > 0) obj.insert(QStringLiteral("file_size"), req.fileSize);
    if (!req.mimeType.trimmed().isEmpty()) obj.insert(QStringLiteral("mime_type"), req.mimeType.trimmed());
    if (!req.fileUrl.trimmed().isEmpty()) obj.insert(QStringLiteral("file_url"), req.fileUrl.trimmed());
    if (!req.thumbUrl.trimmed().isEmpty()) obj.insert(QStringLiteral("thumb_url"), req.thumbUrl.trimmed());
    return QString::fromUtf8(toJsonBytes(obj));
}

QString buildPayload(const EmptyReq &req)
{
    Q_UNUSED(req);
    return QStringLiteral("{}");
}

bool sendPacket(QTcpSocket *socket, chat::MsgType type, const QString &payload)
{
    if (socket == nullptr || socket->state() != QAbstractSocket::ConnectedState) {
        return false;
    }

    const QByteArray bytes = payload.toUtf8();
    std::vector<char> out;
    chat::append_packet(out, type, std::string(bytes.constData(), static_cast<size_t>(bytes.size())));
    socket->write(out.data(), static_cast<qint64>(out.size()));
    return true;
}

} // namespace clientproto
