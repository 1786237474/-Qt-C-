#include "loginwindow.h"
#include "app_config.h"
#include "client_protocol.h"
#include "packet.h"
#include "registerwindow.h"
#include "response_parser.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QToolButton>
#include <QVBoxLayout>

static void showWarn(QWidget *parent, const QString &text, const QString &type = "提示")
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(type);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);
    box.setAttribute(Qt::WA_StyledBackground, true);
    box.setStyleSheet(
        "QMessageBox { background: #ffffff; }"
        "QLabel { color: #222222; background: transparent; }"
        "QPushButton { min-width: 72px; }"
        );
    box.exec();
}

static QPixmap makeCircleAvatar(const QPixmap &src, int size)
{
    if (src.isNull() || size <= 0) {
        return QPixmap();
    }
    const QPixmap scaled = src.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, scaled);
    return out;
}

LoginWindow::LoginWindow(QWidget *parent)
    : QDialog(parent)
    , card_(nullptr)
    , avatarLabel_(nullptr)
    , accountEdit_(nullptr)
    , passwordEdit_(nullptr)
    , accountDropButton_(nullptr)
    , accountClearButton_(nullptr)
    , passwordClearButton_(nullptr)
    , autoLoginCheck_(nullptr)
    , rememberPasswordCheck_(nullptr)
    , loginButton_(nullptr)
    , closeButton_(nullptr)
    , settingsButton_(nullptr)
    , registerButton_(nullptr)
    , socket_(new QTcpSocket(this))
{
    setWindowFlags( Qt::FramelessWindowHint |Qt::Dialog);
    setFixedSize(320, 460);
    setMouseTracking(true);

    buildUi();
    loadAccounts();
    bindSignals();
    updateClearButtons();
}

void LoginWindow::buildUi()
{
    card_ = new QFrame(this);
    card_->setFixedSize(320,460);
    card_->setStyleSheet(
        "QFrame { background: #e6f3ff; border-radius: 10px; }"
        );
    auto *root = new QVBoxLayout(card_);
    root->setContentsMargins(5, 5, 5, 30);
    root->setSpacing(10);

    setAttribute(Qt::WA_TranslucentBackground);
    setObjectName("loginwindow");
    setStyleSheet(
        "#loginwindow { background: transparent;}"
        );

    // 第1行：右上角按钮
    auto *topRow = new QHBoxLayout(card_);
    topRow->addStretch();

    settingsButton_ = new QPushButton("☰", card_);
    settingsButton_->setFixedSize(24, 24);
    settingsButton_->setAutoDefault(false);

    closeButton_ = new QPushButton("X", card_);
    closeButton_->setFixedSize(24, 24);
    closeButton_->setAutoDefault(false);

    topRow->addWidget(settingsButton_);
    topRow->addWidget(closeButton_);
    root->addLayout(topRow);

    // 第2行：头像
    avatarLabel_ = new QLabel(card_);
    avatarLabel_->setFixedSize(80, 80);
    avatarLabel_->setStyleSheet("QLabel { background: #222; border-radius: 40px; color: #ffffff; font-weight: 700; }");
    avatarLabel_->setAlignment(Qt::AlignCenter);
    avatarLabel_->setText(QStringLiteral("?"));

    auto *avatarRow = new QHBoxLayout();
    avatarRow->addStretch();
    avatarRow->addWidget(avatarLabel_);
    avatarRow->addStretch();
    root->addLayout(avatarRow);

    root->addSpacing(8);

    auto *accountAndpasswordRow = new QWidget(card_);
    accountAndpasswordRow->setFixedHeight(140);
    accountAndpasswordRow->setFixedWidth(260);
    accountAndpasswordRow->setStyleSheet("QWidget{"
                                         "background:transparent;"
                                         "}");
    auto *accountAndpasswordLayout = new QVBoxLayout(accountAndpasswordRow);
    accountAndpasswordLayout->setContentsMargins(0,0,0,0);
    accountAndpasswordLayout->setSpacing(6);

    // 第3行：账号输入（清空 + 下拉）
    auto *accountRowWrap = new QFrame(accountAndpasswordRow);
    accountRowWrap->setStyleSheet("QFrame { background: #fff; border-radius: 10px;"
                                  "}");
    accountRowWrap->setFixedHeight(40);
    auto *accountLayout = new QHBoxLayout(accountRowWrap);
    accountLayout->setContentsMargins(10, 6, 10, 6);
    accountLayout->setSpacing(6);

    accountEdit_ = new QLineEdit(accountRowWrap);
    accountEdit_->setPlaceholderText("账号");
    accountEdit_->setFrame(false);

    accountClearButton_ = new QToolButton(accountRowWrap);
    accountClearButton_->setText("×");
    accountClearButton_->setFixedSize(20, 20);

    accountDropButton_ = new QToolButton(accountRowWrap);
    accountDropButton_->setText("˅");
    accountDropButton_->setFixedSize(20, 20);

    accountLayout->addWidget(accountEdit_, 1);
    accountLayout->addWidget(accountClearButton_);
    accountLayout->addWidget(accountDropButton_);
    accountAndpasswordLayout->addWidget(accountRowWrap);

    // 第4行：密码输入（清空）
    auto *passwordRowWrap = new QFrame(accountAndpasswordRow);
    passwordRowWrap->setStyleSheet("QFrame { background: #fff; border-radius: 10px; }");
    passwordRowWrap->setFixedHeight(40);
    auto *passwordLayout = new QHBoxLayout(passwordRowWrap);
    passwordLayout->setContentsMargins(10, 6, 10, 6);
    passwordLayout->setSpacing(6);

    passwordEdit_ = new QLineEdit(passwordRowWrap);
    passwordEdit_->setPlaceholderText("密码");
    passwordEdit_->setEchoMode(QLineEdit::Password);
    passwordEdit_->setFrame(false);

    passwordClearButton_ = new QToolButton(passwordRowWrap);
    passwordClearButton_->setText("×");
    passwordClearButton_->setFixedSize(20, 20);

    passwordLayout->addWidget(passwordEdit_, 1);
    passwordLayout->addWidget(passwordClearButton_);
    accountAndpasswordLayout->addWidget(passwordRowWrap);

    // 第5行：自动登录 + 记住密码
    auto *checkRow = new QHBoxLayout();

    autoLoginCheck_ = new QCheckBox("自动登录", accountAndpasswordRow);
    rememberPasswordCheck_ = new QCheckBox("记住密码", accountAndpasswordRow);
    rememberPasswordCheck_->setChecked(true);

    checkRow->addWidget(autoLoginCheck_);
    checkRow->addStretch();
    checkRow->addWidget(rememberPasswordCheck_);
    accountAndpasswordLayout->addLayout(checkRow);

    root->addWidget(accountAndpasswordRow,0,Qt::AlignCenter);
    // 第6行：登录按钮
    loginButton_ = new QPushButton("登录", card_);
    loginButton_->setFixedHeight(40);
    loginButton_->setFixedWidth(260);
    loginButton_->setObjectName("loginButton");

    root->addSpacing(20);
    root->addWidget(loginButton_,0,Qt::AlignCenter);

    root->addStretch();

    // 第7行：忘记密码 / 注册账号
    auto *linkRow = new QHBoxLayout();
    auto *forgotBtn = new QPushButton("忘记密码", card_);
    registerButton_ = new QPushButton("注册账号", card_);
    forgotBtn->setFlat(true);
    registerButton_->setFlat(true);
    forgotBtn->setStyleSheet("QPushButton { color: #2f7dd5; border: none; }");
    registerButton_->setStyleSheet("QPushButton { color: #2f7dd5; border: none; }");

    linkRow->addStretch();
    linkRow->addWidget(forgotBtn);
    linkRow->addSpacing(10);
    linkRow->addWidget(registerButton_);
    linkRow->addStretch();
    root->addLayout(linkRow);

    accountEdit_->installEventFilter(this);
    passwordEdit_->installEventFilter(this);
}

void LoginWindow::bindSignals()
{
    connect(closeButton_, &QPushButton::clicked, this, &QDialog::reject);

    connect(settingsButton_, &QPushButton::clicked, this, [this]() {
        QDialog dlg(this);
        dlg.setWindowTitle("设置");
        dlg.resize(420, 280);
        dlg.setStyleSheet(
               "QDialog { background: #ffffff; }"
               "QLabel { color: #000000; }"
               "QPushButton { min-width: 72px; }"
            );
        dlg.exec();
    });

    connect(accountDropButton_, &QToolButton::clicked, this, &LoginWindow::showAccountMenu);

    connect(accountClearButton_, &QToolButton::clicked, accountEdit_, &QLineEdit::clear);
    connect(passwordClearButton_, &QToolButton::clicked, passwordEdit_, &QLineEdit::clear);

    connect(accountEdit_, &QLineEdit::textChanged, this, [this]() { updateClearButtons(); });
    connect(accountEdit_, &QLineEdit::textChanged, this, [this]() {
        updateLoginAvatarForAccount(accountEdit_->text().trimmed());
    });
    connect(passwordEdit_, &QLineEdit::textChanged, this, [this]() { updateClearButtons(); });

    connect(loginButton_, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);

    connect(socket_, &QTcpSocket::connected, this, &LoginWindow::onLoginConnected);
    connect(socket_, &QTcpSocket::readyRead, this, &LoginWindow::onLoginReadyRead);
    connect(socket_, qOverload<QAbstractSocket::SocketError>(&QAbstractSocket::errorOccurred),
            this, &LoginWindow::onLoginSocketError);

    connect(registerButton_, &QPushButton::clicked, this, [this]() {
        auto *w = new RegisterWindow(this);
        w->setAttribute(Qt::WA_DeleteOnClose, true);
        w->show(); // 非模态，两个窗口可同时操作
    });
}

void LoginWindow::onLoginClicked()
{
    const QString account = accountEdit_->text().trimmed();
    const QString password = passwordEdit_->text();

    const QRegularExpression re("^[A-Za-z0-9]+$");

    if (account.isEmpty()) {
        showWarn(this, "账号不能为空。");
        return;
    }
    if (!re.match(account).hasMatch()) {
        showWarn(this, "账号必须是英文和数字组合，不能包含特殊字符。");
        return;
    }
    if (password.isEmpty()) {
        showWarn(this, "密码不能为空。");
        return;
    }

    pendingAccount_ = account;
    pendingPassword_ = password;
    loginSucceeded_ = false;
    inbuf_.clear();

    loginButton_->setEnabled(false);
    socket_->abort();
    socket_->connectToHost(appcfg::kServerHost, appcfg::kServerPort);
}

void LoginWindow::onLoginConnected()
{
    sendLoginRequest(pendingAccount_, pendingPassword_);
}

void LoginWindow::sendLoginRequest(const QString &account, const QString &password)
{
    clientproto::LoginReq req;
    req.account = account;
    req.password = password;
    clientproto::sendPacket(socket_, chat::MSG_LOGIN, clientproto::buildPayload(req));
}

void LoginWindow::onLoginReadyRead()
{
    const QByteArray bytes = socket_->readAll();
    inbuf_.insert(inbuf_.end(), bytes.begin(), bytes.end());

    while (true) {
        chat::Packet pkt;
        bool fatalError = false;
        if (!chat::try_parse_one(inbuf_, pkt, fatalError)) {
            if (fatalError) {
                showWarn(this, "收到非法响应数据。");
                loginButton_->setEnabled(true);
            }
            return;
        }

        // [修改] 只处理登录成功/失败两种应答类型
        if (pkt.type != chat::MSG_LOGIN_OK && pkt.type != chat::MSG_LOGIN_ERROR) {
            continue;
        }

        // [修改] 登录失败：优先解析标准 envelope，失败时回退纯文本。
        if (pkt.type == chat::MSG_LOGIN_ERROR) {
            const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
            if (env.valid) {
                showWarn(this, env.message.isEmpty() ? "登录失败。" : env.message);
            } else {
                const QString reason = responseparser::parseErrorMessage(pkt.payload, QStringLiteral("登录失败。"));
                showWarn(this, reason);
            }
            loginButton_->setEnabled(true);
            return;
        }

        // [修改] 登录成功：从 envelope.data 读取资料，兼容旧格式直接对象。
        UserInfo user;
        // [增加] 透传登录账号给主页面用于后续同步与消息发送
        user.account = pendingAccount_;
        user.password = pendingPassword_;
        user.nickName = pendingAccount_; // [增加] 默认回退为账号
        user.signature = QStringLiteral("个性签名：这个人很懒，暂未填写。"); // [增加] 默认签名
        {
            QJsonObject data;
            const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
            if (env.valid) {
                data = env.data;
            } else {
                responseparser::parseJsonObject(pkt.payload, data);
            }
            if (!data.isEmpty()) {
                const QString nick = data.value("nickname").toString();
                const QString sign = data.value("signature").toString();
                user.nickName = nick.isEmpty() ? pendingAccount_ : nick; // [修改] 防空昵称
                if (!sign.isEmpty()) { // [修改] 仅在服务端提供签名时覆盖默认值
                    user.signature = sign;
                }
                user.avatar = data.value("avatar").toString();
            }
        }
        SavedAccount data;
        data.account = pendingAccount_;
        data.rememberPassword = rememberPasswordCheck_->isChecked();
        data.password = data.rememberPassword ? pendingPassword_ : QString();

        const int idx = findAccountIndex(data.account);
        if (idx >= 0) {
            accounts_[idx] = data;
        } else {
            accounts_.push_back(data);
        }
        saveAccounts();

        loginButton_->setEnabled(true);

        loginSucceeded_ = true;
        if (socket_ != nullptr) {
            socket_->disconnectFromHost();
        }

        emit loginSuccess(user);
        accept();
        return;
    }
}

void LoginWindow::onLoginSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    if (loginSucceeded_) {
        return;
    }
    showWarn(this, socket_->errorString(), "网络错误");
    loginButton_->setEnabled(true);
}


bool LoginWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == accountEdit_ || watched == passwordEdit_) {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) {
            updateClearButtons();
        }
    }
    return QDialog::eventFilter(watched, event);
}

void LoginWindow::updateClearButtons()
{
    accountClearButton_->setVisible(accountEdit_->hasFocus() && !accountEdit_->text().isEmpty());
    passwordClearButton_->setVisible(passwordEdit_->hasFocus() && !passwordEdit_->text().isEmpty());
}

void LoginWindow::showAccountMenu()
{
    QWidget *anchor = accountDropButton_->parentWidget(); // accountRowWrap
    if (anchor == nullptr) {
        return;
    }

    QDialog popup(this, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    popup.setObjectName("accountPopup");
    popup.setAttribute(Qt::WA_TranslucentBackground, true); // 关键：窗口本体透明
    popup.setStyleSheet("QDialog#accountPopup { background: transparent; }");
    popup.setSizeGripEnabled(false);

    auto *outer = new QVBoxLayout(&popup);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *panel = new QFrame(&popup);
    panel->setObjectName("accountPopupPanel");
    panel->setStyleSheet(
        "QFrame#accountPopupPanel {"
        "  background: #ffffff;"
        "  border: 1px solid #dcdfe6;"
        "  border-radius: 8px;"
        "}"
        "QListWidget, QListWidget::viewport {"
        "  background: transparent;"
        "  border: none;"
        "}"
        "QToolButton { border: none; background: transparent; color: #999999; }"
        "QToolButton:hover { background: #f2f3f5; border-radius: 4px; color: #333333; }"
        );
    outer->addWidget(panel);

    auto *root = new QVBoxLayout(panel);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(0);

    auto *list = new QListWidget(panel);
    list->setFrameShape(QFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setSpacing(0);
    root->addWidget(list);

    const int rowHeight = 34;

    if (accounts_.isEmpty()) {
        auto *item = new QListWidgetItem(list);
        item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
        item->setSizeHint(QSize(10, rowHeight));

        auto *row = new QWidget(list);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(10, 0, 10, 0);
        rowLayout->addWidget(new QLabel("暂无已保存账号", row));
        list->setItemWidget(item, row);
    } else {
        for (const SavedAccount &saved : accounts_) {
            auto *item = new QListWidgetItem(list);
            item->setData(Qt::UserRole, saved.account);
            item->setSizeHint(QSize(10, rowHeight));

            auto *row = new QWidget(list);
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(10, 0, 6, 0);
            rowLayout->setSpacing(6);

            auto *nameLabel = new QLabel(saved.account, row);
            auto *deleteBtn = new QToolButton(row);
            deleteBtn->setText("×");
            deleteBtn->setFixedSize(20, 20);

            rowLayout->addWidget(nameLabel, 1);
            rowLayout->addWidget(deleteBtn);

            list->setItemWidget(item, row);

            connect(deleteBtn, &QToolButton::clicked, &popup, [this, list, item, account = saved.account, &popup]() {
                const int idx = findAccountIndex(account);
                if (idx >= 0) {
                    accounts_.removeAt(idx);
                    saveAccounts();
                }

                if (accountEdit_->text() == account) {
                    accountEdit_->clear();
                    passwordEdit_->clear();
                    updateClearButtons();
                }

                delete list->takeItem(list->row(item));

                if (list->count() == 0) {
                    popup.close();
                }
            });
        }
    }

    connect(list, &QListWidget::itemClicked, &popup, [this, &popup](QListWidgetItem *item) {
        const QString account = item->data(Qt::UserRole).toString();
        if (account.isEmpty()) {
            return;
        }

        accountEdit_->setText(account);

        const int idx = findAccountIndex(account);
        if (idx >= 0 && accounts_[idx].rememberPassword) {
            passwordEdit_->setText(accounts_[idx].password);
            rememberPasswordCheck_->setChecked(true);
        } else {
            passwordEdit_->clear();
        }

        updateLoginAvatarForAccount(account);
        updateClearButtons();
        popup.accept();
    });

    const int visibleRows = qMin(3, qMax(1, list->count()));
    const int popupHeight = visibleRows * rowHeight + 8;
    popup.resize(anchor->width(), popupHeight);
    popup.move(anchor->mapToGlobal(QPoint(0, anchor->height() + 10)));
    popup.exec();
}

QString LoginWindow::storageFilePath() const
{
    const QString dirPath = QCoreApplication::applicationDirPath() + "/userlogin";
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return dirPath + "/accounts.json";
}

QString LoginWindow::mainCacheFilePathForAccount(const QString &account) const
{
    const QString trimmed = account.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }
    const QString dirPath = QCoreApplication::applicationDirPath() + "/cache";
    return dirPath + "/" + trimmed + "_main_cache.json";
}

QString LoginWindow::resolveSavedAvatarPathForAccount(const QString &account) const
{
    QFile f(mainCacheFilePathForAccount(account));
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return QString();
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return QString();
    }

    const QJsonObject self = doc.object().value(QStringLiteral("self")).toObject();
    const QString avatarLocalPath = self.value(QStringLiteral("avatar_local_path")).toString().trimmed();
    if (!avatarLocalPath.isEmpty() && QFile::exists(avatarLocalPath)) {
        return avatarLocalPath;
    }
    return QString();
}

void LoginWindow::updateLoginAvatarForAccount(const QString &account)
{
    if (avatarLabel_ == nullptr) {
        return;
    }

    const QString avatarPath = resolveSavedAvatarPathForAccount(account);
    if (!avatarPath.isEmpty()) {
        const QPixmap px(avatarPath);
        const QPixmap circle = makeCircleAvatar(px, 80);
        if (!circle.isNull()) {
            avatarLabel_->setPixmap(circle);
            avatarLabel_->setText(QString());
            avatarLabel_->setStyleSheet("QLabel { background: transparent; }");
            return;
        }
    }

    avatarLabel_->setPixmap(QPixmap());
    avatarLabel_->setText(QStringLiteral("?"));
    avatarLabel_->setStyleSheet("QLabel { background: #222; border-radius: 40px; color: #ffffff; font-weight: 700; }");
}

int LoginWindow::findAccountIndex(const QString &account) const
{
    for (int i = 0; i < accounts_.size(); ++i) {
        if (accounts_[i].account == account) {
            return i;
        }
    }
    return -1;
}

void LoginWindow::loadAccounts()
{
    accounts_.clear();

    QFile file(storageFilePath());
    if (!file.exists()) {
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    const QByteArray content = file.readAll();
    file.close();

    const QJsonDocument doc = QJsonDocument::fromJson(content);
    if (!doc.isArray()) {
        return;
    }

    const QJsonArray arr = doc.array();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            continue;
        }
        const QJsonObject obj = v.toObject();

        SavedAccount item;
        item.account = obj.value("account").toString();
        item.password = obj.value("password").toString();
        item.rememberPassword = obj.value("rememberPassword").toBool(false);

        if (!item.account.isEmpty()) {
            accounts_.push_back(item);
        }
    }

    updateLoginAvatarForAccount(accountEdit_ == nullptr ? QString() : accountEdit_->text().trimmed());
}

void LoginWindow::saveAccounts() const
{
    QJsonArray arr;
    for (const SavedAccount &item : accounts_) {
        QJsonObject obj;
        obj.insert("account", item.account);
        obj.insert("password", item.password);
        obj.insert("rememberPassword", item.rememberPassword);
        arr.append(obj);
    }

    QFile file(storageFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }

    file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    file.close();
}

void LoginWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        dragOffset_ = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }

    QDialog::mousePressEvent(event);
}

void LoginWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (dragging_ && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - dragOffset_);
        event->accept();
        return;
    }

    QDialog::mouseMoveEvent(event);
}

void LoginWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        event->accept();
        return;
    }

    QDialog::mouseReleaseEvent(event);
}