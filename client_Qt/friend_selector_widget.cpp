#include "friend_selector_widget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

FriendSelectorWidget::FriendSelectorWidget(QWidget *parent)
    : QWidget(parent)
    , searchEdit_(new QLineEdit(this))
    , candidateList_(new QListWidget(this))
    , selectedList_(new QListWidget(this))
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    auto *leftPanel = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);
    searchEdit_->setPlaceholderText(QStringLiteral("搜索好友昵称/账号"));
    candidateList_->setFrameShape(QFrame::NoFrame);
    leftLayout->addWidget(searchEdit_);
    leftLayout->addWidget(candidateList_, 1);

    auto *rightPanel = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);
    auto *title = new QLabel(QStringLiteral("已选好友"), rightPanel);
    selectedList_->setFrameShape(QFrame::NoFrame);
    rightLayout->addWidget(title);
    rightLayout->addWidget(selectedList_, 1);

    root->addWidget(leftPanel, 1);
    root->addWidget(rightPanel, 1);

    connect(searchEdit_, &QLineEdit::textChanged, this, [this]() {
        rebuildCandidates();
    });

    connect(candidateList_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        const QString account = item->data(Qt::UserRole).toString();
        if (account.isEmpty()) {
            return;
        }
        if (selectedAccounts_.contains(account)) {
            selectedAccounts_.remove(account);
        } else {
            selectedAccounts_.insert(account);
        }
        rebuildCandidates();
        rebuildSelected();
        emit selectionChanged();
    });
}

void FriendSelectorWidget::setFriends(const QList<model::FriendItem> &friends, const QString &selfAccount)
{
    friends_ = friends;
    selfAccount_ = selfAccount;

    std::sort(friends_.begin(), friends_.end(), [](const model::FriendItem &a, const model::FriendItem &b) {
        const QString an = a.nickname.isEmpty() ? a.account : a.nickname;
        const QString bn = b.nickname.isEmpty() ? b.account : b.nickname;
        return an.toLower() < bn.toLower();
    });

    rebuildCandidates();
    rebuildSelected();
}

void FriendSelectorWidget::setSelectedAccounts(const QSet<QString> &accounts)
{
    selectedAccounts_ = accounts;
    rebuildCandidates();
    rebuildSelected();
    emit selectionChanged();
}

QSet<QString> FriendSelectorWidget::selectedAccounts() const
{
    return selectedAccounts_;
}

QStringList FriendSelectorWidget::selectedAccountsWithoutSelf() const
{
    QStringList out;
    for (const QString &account : selectedAccounts_) {
        if (!account.isEmpty() && account != selfAccount_) {
            out.push_back(account);
        }
    }
    return out;
}

void FriendSelectorWidget::rebuildCandidates()
{
    candidateList_->clear();

    const QString keyword = searchEdit_->text().trimmed().toLower();
    for (const model::FriendItem &f : friends_) {
        if (f.account.isEmpty() || f.account == selfAccount_) {
            continue;
        }

        const QString nickname = f.nickname.isEmpty() ? f.account : f.nickname;
        if (!keyword.isEmpty() && !nickname.toLower().contains(keyword) && !f.account.toLower().contains(keyword)) {
            continue;
        }

        auto *item = new QListWidgetItem(candidateList_);
        item->setData(Qt::UserRole, f.account);
        item->setSizeHint(QSize(120, 46));

        auto *row = new QWidget(candidateList_);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(8);

        auto *mark = new QLabel(selectedAccounts_.contains(f.account) ? QStringLiteral("✓") : QStringLiteral("○"), row);
        mark->setFixedWidth(16);
        mark->setStyleSheet(QStringLiteral("font-weight:700; color:#2563eb;"));

        auto *avatar = new QLabel(initialsFromName(nickname), row);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setFixedSize(28, 28);
        avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:14px; font-weight:600;")
                                  .arg(avatarColorForKey(f.account)));

        auto *nameWrap = new QWidget(row);
        auto *nameLayout = new QVBoxLayout(nameWrap);
        nameLayout->setContentsMargins(0, 0, 0, 0);
        nameLayout->setSpacing(1);
        auto *nameLabel = new QLabel(nickname, nameWrap);
        auto *accountLabel = new QLabel(f.account, nameWrap);
        accountLabel->setStyleSheet(QStringLiteral("font-size:11px; color:#9aa3af;"));
        nameLayout->addWidget(nameLabel);
        nameLayout->addWidget(accountLabel);

        layout->addWidget(mark);
        layout->addWidget(avatar);
        layout->addWidget(nameWrap, 1);
        candidateList_->setItemWidget(item, row);
    }
}

void FriendSelectorWidget::rebuildSelected()
{
    selectedList_->clear();

    for (const model::FriendItem &f : friends_) {
        if (f.account.isEmpty() || f.account == selfAccount_) {
            continue;
        }
        if (!selectedAccounts_.contains(f.account)) {
            continue;
        }

        const QString nickname = f.nickname.isEmpty() ? f.account : f.nickname;

        auto *item = new QListWidgetItem(selectedList_);
        item->setData(Qt::UserRole, f.account);
        item->setSizeHint(QSize(120, 44));

        auto *row = new QWidget(selectedList_);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(8);

        auto *avatar = new QLabel(initialsFromName(nickname), row);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setFixedSize(28, 28);
        avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:14px; font-weight:600;")
                                  .arg(avatarColorForKey(f.account)));

        auto *nameLabel = new QLabel(nickname, row);
        auto *removeBtn = new QPushButton(QStringLiteral("移除"), row);
        removeBtn->setFixedHeight(24);

        layout->addWidget(avatar);
        layout->addWidget(nameLabel, 1);
        layout->addWidget(removeBtn);
        selectedList_->setItemWidget(item, row);

        connect(removeBtn, &QPushButton::clicked, this, [this, account = f.account]() {
            selectedAccounts_.remove(account);
            rebuildCandidates();
            rebuildSelected();
            emit selectionChanged();
        });
    }
}

QString FriendSelectorWidget::initialsFromName(const QString &name)
{
    const QString text = name.trimmed();
    if (text.isEmpty()) {
        return QStringLiteral("?");
    }
    return text.left(1).toUpper();
}

QString FriendSelectorWidget::avatarColorForKey(const QString &key)
{
    const QStringList palette{
        QStringLiteral("#6BA4FF"),
        QStringLiteral("#4DB6AC"),
        QStringLiteral("#F7A35C"),
        QStringLiteral("#E57373"),
        QStringLiteral("#81C784"),
        QStringLiteral("#7986CB")
    };
    const uint hash = qHash(key);
    return palette.at(static_cast<int>(hash % static_cast<uint>(palette.size())));
}
