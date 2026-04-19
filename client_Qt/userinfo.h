#ifndef USERINFO_H
#define USERINFO_H

#include <QString>

struct UserInfo
{
    // [增加] 登录账号（用于主页面建立会话连接）
    QString account;
    QString password;
    QString nickName;
    QString signature;
    QString avatar;
};

#endif