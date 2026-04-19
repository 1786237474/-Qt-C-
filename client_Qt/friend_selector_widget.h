#pragma once

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "chat_models.h"

class QLineEdit;
class QListWidget;
class QListWidgetItem;

class FriendSelectorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FriendSelectorWidget(QWidget *parent = nullptr);

    void setFriends(const QList<model::FriendItem> &friends, const QString &selfAccount);
    void setSelectedAccounts(const QSet<QString> &accounts);

    QSet<QString> selectedAccounts() const;
    QStringList selectedAccountsWithoutSelf() const;

signals:
    void selectionChanged();

private:
    void rebuildCandidates();
    void rebuildSelected();
    static QString initialsFromName(const QString &name);
    static QString avatarColorForKey(const QString &key);

private:
    QLineEdit *searchEdit_;
    QListWidget *candidateList_;
    QListWidget *selectedList_;

    QList<model::FriendItem> friends_;
    QSet<QString> selectedAccounts_;
    QString selfAccount_;
};
