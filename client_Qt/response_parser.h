#pragma once

#include <QString>
#include <QJsonObject>
class QJsonObject;

namespace responseparser {

struct StandardResponse {
    bool valid = false;
    bool ok = false;
    QString code;
    QString message;
    QJsonObject data;
};

struct EventEnvelope {
    bool valid = false;
    QString event;
    QJsonObject data;
};

struct OkResponse {
    bool valid = false;
    bool ok = false;
    QString reason;
    QJsonObject data;
};

QString parseText(const std::string &payload);
bool parseJsonObject(const std::string &payload, QJsonObject &obj);
StandardResponse parseStandardResponse(const std::string &payload);
EventEnvelope parseEventEnvelope(const std::string &payload);
OkResponse parseOkResponse(const std::string &payload);
QString parseErrorMessage(const std::string &payload, const QString &fallback = QString());

} // namespace responseparser
