#include "response_parser.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace responseparser {

QString parseText(const std::string &payload)
{
    return QString::fromUtf8(payload.data(), static_cast<int>(payload.size()));
}

bool parseJsonObject(const std::string &payload, QJsonObject &obj)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(
        QByteArray(payload.data(), static_cast<int>(payload.size())), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    obj = doc.object();
    return true;
}

StandardResponse parseStandardResponse(const std::string &payload)
{
    StandardResponse out;
    QJsonObject obj;
    if (!parseJsonObject(payload, obj)) {
        return out;
    }

    if (!obj.contains(QStringLiteral("ok")) ||
        !obj.contains(QStringLiteral("code")) ||
        !obj.contains(QStringLiteral("message"))) {
        return out;
    }

    out.valid = true;
    out.ok = obj.value(QStringLiteral("ok")).toBool(false);
    out.code = obj.value(QStringLiteral("code")).toString();
    out.message = obj.value(QStringLiteral("message")).toString();
    out.data = obj.value(QStringLiteral("data")).toObject();
    return out;
}

EventEnvelope parseEventEnvelope(const std::string &payload)
{
    EventEnvelope out;
    QJsonObject obj;
    if (!parseJsonObject(payload, obj)) {
        return out;
    }

    if (!obj.contains(QStringLiteral("event")) || !obj.contains(QStringLiteral("data"))) {
        return out;
    }

    out.valid = true;
    out.event = obj.value(QStringLiteral("event")).toString();
    out.data = obj.value(QStringLiteral("data")).toObject();
    return out;
}

OkResponse parseOkResponse(const std::string &payload)
{
    OkResponse out;
    const StandardResponse env = parseStandardResponse(payload);
    if (!env.valid) {
        return out;
    }

    out.valid = true;
    out.ok = env.ok;
    out.reason = env.message;
    if (out.reason.isEmpty()) {
        QJsonObject obj;
        if (parseJsonObject(payload, obj)) {
            out.reason = obj.value(QStringLiteral("reason")).toString();
        }
    }
    out.data = env.data;
    return out;
}

QString parseErrorMessage(const std::string &payload, const QString &fallback)
{
    const StandardResponse env = parseStandardResponse(payload);
    if (env.valid && !env.message.isEmpty()) {
        return env.message;
    }

    QJsonObject obj;
    if (parseJsonObject(payload, obj)) {
        const QString reason = obj.value(QStringLiteral("reason")).toString();
        if (!reason.isEmpty()) {
            return reason;
        }
    }

    const QString text = parseText(payload);
    if (!text.isEmpty()) {
        return text;
    }
    return fallback;
}

} // namespace responseparser
