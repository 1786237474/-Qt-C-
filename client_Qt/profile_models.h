#pragma once

#include <QJsonObject>
#include <QString>

namespace profile {

struct UserProfile {
    QString userId;
    QString account;
    QString nickname;
    QString signature;
    QString avatarUrl;
    QString gender;      // unknown / male / female
    QString birthday;    // yyyy-MM-dd
    QString country;
    QString province;
    QString city;
};

struct GroupProfile {
    QString conversationId;
    QString groupName;
    QString avatarUrl;
    int memberCount = 0;
    QString ownerUserId;
    QString description;
    qint64 createdAt = 0;
};

inline UserProfile userProfileFromJson(const QJsonObject &obj)
{
    UserProfile out;
    out.userId = obj.value(QStringLiteral("user_id")).toVariant().toString();
    out.account = obj.value(QStringLiteral("account")).toString();
    out.nickname = obj.value(QStringLiteral("nickname")).toString();
    out.signature = obj.value(QStringLiteral("signature")).toString();
    out.avatarUrl = obj.value(QStringLiteral("avatar_url")).toString();
    if (out.avatarUrl.isEmpty()) {
        out.avatarUrl = obj.value(QStringLiteral("avatar")).toString();
    }
    out.gender = obj.value(QStringLiteral("gender")).toString(QStringLiteral("unknown"));
    out.birthday = obj.value(QStringLiteral("birthday")).toString();
    out.country = obj.value(QStringLiteral("country")).toString();
    out.province = obj.value(QStringLiteral("province")).toString();
    out.city = obj.value(QStringLiteral("city")).toString();
    return out;
}

inline QJsonObject userProfileToJson(const UserProfile &p)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("user_id"), p.userId);
    obj.insert(QStringLiteral("account"), p.account);
    obj.insert(QStringLiteral("nickname"), p.nickname);
    obj.insert(QStringLiteral("signature"), p.signature);
    obj.insert(QStringLiteral("avatar_url"), p.avatarUrl);
    obj.insert(QStringLiteral("gender"), p.gender);
    obj.insert(QStringLiteral("birthday"), p.birthday);
    obj.insert(QStringLiteral("country"), p.country);
    obj.insert(QStringLiteral("province"), p.province);
    obj.insert(QStringLiteral("city"), p.city);
    return obj;
}

inline GroupProfile groupProfileFromJson(const QJsonObject &obj)
{
    GroupProfile out;
    out.conversationId = obj.value(QStringLiteral("conversation_id")).toVariant().toString();
    out.groupName = obj.value(QStringLiteral("group_name")).toString();
    out.avatarUrl = obj.value(QStringLiteral("avatar_url")).toString();
    out.memberCount = obj.value(QStringLiteral("member_count")).toInt();
    out.ownerUserId = obj.value(QStringLiteral("owner_user_id")).toVariant().toString();
    out.description = obj.value(QStringLiteral("description")).toString();
    out.createdAt = obj.value(QStringLiteral("created_at")).toVariant().toLongLong();
    return out;
}

} // namespace profile
