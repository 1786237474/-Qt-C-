#include "registerwindow.h"
#include "app_config.h"
#include "client_protocol.h"
#include "packet.h"
#include "response_parser.h"

#include <QAbstractSocket>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QToolButton>

static void showWarn(QWidget *parent, const QString &text,QString type="提示"){
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(type);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);

    // 强制覆盖全局QSS，避免黑底
    box.setAttribute(Qt::WA_StyledBackground, true);
    box.setStyleSheet(
        "QMessageBox { background: #ffffff; }"
        "QLabel { color: #222222; background: transparent; }"
        "QPushButton { min-width: 72px; }"
        );

    box.exec();
}

RegisterWindow::RegisterWindow(QWidget *parent)
    : QDialog(parent)
    , accountEdit_(nullptr)
    , passwordEdit_(nullptr)
    , nicknameEdit_(nullptr)
    , registerButton_(nullptr)
    , socket_(new QTcpSocket(this))
{
    setWindowTitle("注册账号");
    resize(360, 280);
    setModal(false);
    setObjectName("registerwindow");
    setStyleSheet("QDialog#registerwindow{background:#E7F7FF;}");
    buildUi();

    connect(registerButton_, &QPushButton::clicked, this, &RegisterWindow::onRegisterClicked);
    connect(socket_, &QTcpSocket::connected, this, &RegisterWindow::onConnected);
    connect(socket_, &QTcpSocket::readyRead, this, &RegisterWindow::onReadyRead);
    connect(socket_, qOverload<QAbstractSocket::SocketError>(&QAbstractSocket::errorOccurred),
            this, &RegisterWindow::onSocketError);
}

void RegisterWindow::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *panel = new QWidget(this);
    panel->setObjectName("panel");
    panel->setStyleSheet("#panel { background: transparent; }");
    panel->setFixedWidth(300);

    auto *root = new QVBoxLayout(panel);
    root->setContentsMargins(0, 20, 0, 20);
    root->setSpacing(10);

    auto *title = new QLabel("欢迎注册", panel);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 28px; font-weight: 600;");
    root->addWidget(title);
    root->addSpacing(16);

    auto createInputRow = [panel](QLineEdit *&edit, const QString &placeholder, bool isPassword = false) -> QFrame* {
        auto *rowWrap = new QFrame(panel);
        rowWrap->setObjectName("registerInputRow");
        rowWrap->setStyleSheet("#registerInputRow { background:#FFFFFF; border-radius:10px; }");
        rowWrap->setFixedSize(260, 40);

        auto *rowLayout = new QHBoxLayout(rowWrap);
        rowLayout->setContentsMargins(10, 6, 10, 6);
        rowLayout->setSpacing(6);

        edit = new QLineEdit(rowWrap);
        edit->setPlaceholderText(placeholder);
        edit->setFrame(false);
        if (isPassword) {
            edit->setEchoMode(QLineEdit::Password);
        }

        rowLayout->addWidget(edit);

        return rowWrap;
    };
    auto *accountRowWrap = createInputRow(accountEdit_, "输入账号（英文+数字）");
    auto *passwordRowWrap = createInputRow(passwordEdit_, "输入QQ密码", true);
    auto *nicknameRowWrap = createInputRow(nicknameEdit_, "输入昵称");

    root->addWidget(accountRowWrap, 0, Qt::AlignHCenter);
    root->addWidget(passwordRowWrap, 0, Qt::AlignHCenter);
    root->addWidget(nicknameRowWrap, 0, Qt::AlignHCenter);

    root->addSpacing(16);

    registerButton_ = new QPushButton("立即注册");
    registerButton_->setFixedSize(260, 40);
    registerButton_->setObjectName("registerButton");
    root->addWidget(registerButton_, 0, Qt::AlignHCenter);

    outer->addStretch();
    outer->addWidget(panel, 0, Qt::AlignCenter);
    outer->addStretch();
}

void RegisterWindow::onRegisterClicked()
{
    const QString account = accountEdit_->text().trimmed();
    const QString password = passwordEdit_->text();
    const QString nickname = nicknameEdit_->text().trimmed();

    const QRegularExpression re("^[A-Za-z0-9]+$");

    if(account.isEmpty()){
        showWarn(this,  "账号不能为空。");
        return;
    }
    if (!re.match(account).hasMatch()) {
        showWarn(this,"账号必须是英文和数字组合，不能包含特殊字符。");
        return;
    }

    if (password.isEmpty()) {
        showWarn(this,  "密码不能为空。");
        return;
    }

    if (nickname.isEmpty()) {
        showWarn(this, "昵称不能为空。");
        return;
    }

    pendingAccount_ = account;
    pendingPassword_ = password;
    pendingNickname_ = nickname;
    inbuf_.clear();

    registerButton_->setEnabled(false);
    socket_->abort();
    socket_->connectToHost(appcfg::kServerHost, appcfg::kServerPort);
}

void RegisterWindow::onConnected()
{
    sendRegisterRequest(pendingAccount_, pendingPassword_, pendingNickname_);
}

void RegisterWindow::sendRegisterRequest(const QString &account, const QString &password, const QString &nickname)
{
    clientproto::RegisterReq req;
    req.account = account;
    req.password = password;
    req.nickname = nickname;
    clientproto::sendPacket(socket_, chat::MSG_REGISTER_REQ, clientproto::buildPayload(req));
}

void RegisterWindow::onReadyRead()
{
    const QByteArray bytes = socket_->readAll();
    inbuf_.insert(inbuf_.end(), bytes.begin(), bytes.end());

    while (true) {
        chat::Packet pkt;
        bool fatalError = false;
        if (!chat::try_parse_one(inbuf_, pkt, fatalError)) {
            if (fatalError) {
                showWarn(this,"收到非法响应数据。");
                registerButton_->setEnabled(true);
            }
            return;
        }

        if (pkt.type != chat::MSG_REGISTER_RESP) {
            continue;
        }

        // 统一按标准 envelope 解析，message 为主。
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (env.valid) {
            if (env.ok) {
                showWarn(this, "注册成功。");
                registerButton_->setEnabled(true);
                close();
                return;
            }
            showWarn(this, env.message.isEmpty() ? "注册失败。" : env.message);
            registerButton_->setEnabled(true);
            return;
        }

        const QString resp = responseparser::parseText(pkt.payload);

        if (resp == "REGISTER_OK") {
            showWarn(this, "注册成功。");
            registerButton_->setEnabled(true);
            close();
            return;
        }
        if (resp == "ACCOUNT_EXISTS" || resp == "REGISTER_FAIL_ACCOUNT_EXISTS") {
            showWarn(this, "注册失败：账号已被注册。");
            registerButton_->setEnabled(true);
            return;
        }

        showWarn(this, "注册失败。");
        registerButton_->setEnabled(true);
        return;
    }
}

void RegisterWindow::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    showWarn(this, socket_->errorString(),"网络错误");
    registerButton_->setEnabled(true);
}