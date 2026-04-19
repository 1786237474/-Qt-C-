#include "mainwindow.h"
#include "app_config.h"
#include "client_protocol.h"
#include "friend_selector_widget.h"
#include "loginwindow.h"
#include "profile_edit_dialog.h"
#include "response_parser.h"
#include "selectable_bubble_label.h"
#include "attachment_upload.h"
#include "./ui_mainwindow.h"
#include <QDialog>
#include <QDateTime>
#include <QColor>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMenuBar>     // [修改] 隐藏原生菜单栏
#include <QMessageBox>
#include <QMimeDatabase>
#include <QMouseEvent>  // [修改] 无边框拖拽/缩放
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QCryptographicHash>
#include <QClipboard>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QDesktopServices>
#include <QPushButton>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSplitter>    // [修改] 三列与聊天区分割
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>   // [修改] 隐藏原生状态栏
#include <QStyle>
#include <QStyleOption>
#include <QTcpSocket>
#include <QTimer>
#include <QTextEdit>
#include <QShortcut>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <functional>

namespace {
QString messageStatusSuffix(model::MessageStatus status)
{
    if (status == model::MessageStatus::Sending) {
        return QStringLiteral(" [发送中]");
    }
    if (status == model::MessageStatus::Failed) {
        return QStringLiteral(" [发送失败]");
    }
    return QString();
}

class ElidedLabel : public QLabel
{
public:
    explicit ElidedLabel(const QString &text = QString(), QWidget *parent = nullptr)
        : QLabel(text, parent)
        , fullText_(text)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    void setFullText(const QString &text)
    {
        fullText_ = text;
        updateElide();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        updateElide();
    }

private:
    void updateElide()
    {
        const QFontMetrics fm(font());
        setText(fm.elidedText(fullText_, Qt::ElideRight, qMax(20, width())));
        setToolTip(fullText_);
    }

    QString fullText_;
};

QString initialsFromName(const QString &name)
{
    const QString text = name.trimmed();
    if (text.isEmpty()) {
        return QStringLiteral("?");
    }
    return text.left(1).toUpper();
}

QString resolveAvatarLocalPathGeneric(const QString &avatarValue)
{
    const QString value = avatarValue.trimmed();
    if (value.isEmpty()) {
        return QString();
    }
    if (QFile::exists(value)) {
        return value;
    }

    if (value.startsWith('/')) {
        const QString rel = value.mid(1);
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString cwd = QDir::currentPath();
        const QStringList candidates{
            QDir(cwd).filePath(rel),
            QDir(cwd).filePath(QStringLiteral("server/") + rel),
            QDir(appDir).filePath(rel),
            QDir(appDir).filePath(QStringLiteral("../") + rel),
            QDir(appDir).filePath(QStringLiteral("../../") + rel),
            QDir(appDir).filePath(QStringLiteral("../../../server/") + rel)
        };
        for (const QString &path : candidates) {
            if (QFile::exists(path)) {
                return path;
            }
        }
    }
    return QString();
}

QPixmap makeCircularPixmap(const QPixmap &src, int size)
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

QString msgTypeToString(chat::MsgType type)
{
    switch (type) {
    case chat::MSG_LOGIN: return QStringLiteral("MSG_LOGIN");
    case chat::MSG_LOGIN_OK: return QStringLiteral("MSG_LOGIN_OK");
    case chat::MSG_LOGIN_ERROR: return QStringLiteral("MSG_LOGIN_ERROR");
    case chat::MSG_REGISTER_REQ: return QStringLiteral("MSG_REGISTER_REQ");
    case chat::MSG_REGISTER_RESP: return QStringLiteral("MSG_REGISTER__RESP");
    case chat::MSG_SYNC_REQ: return QStringLiteral("MSG_SYNC_REQ");
    case chat::MSG_SYNC_RESP: return QStringLiteral("MSG_SYNC_RESP");
    case chat::MSG_CHAT: return QStringLiteral("MSG_CHAT");
    case chat::MSG_CHAT_EVENT: return QStringLiteral("MSG_CHAT_EVENT");
    case chat::MSG_HISTORY_REQ: return QStringLiteral("MSG_HISTORY_REQ");
    case chat::MSG_HISTORY_RESP: return QStringLiteral("MSG_HISTORY_RESP");
    case chat::MSG_FRIEND_ADD_REQ: return QStringLiteral("MSG_FRIEND_ADD_REQ");
    case chat::MSG_FRIEND_ADD_RESP: return QStringLiteral("MSG_FRIEND_ADD_RESP");
    case chat::MSG_GROUP_CREATE_REQ: return QStringLiteral("MSG_GROUP_CREATE_REQ");
    case chat::MSG_GROUP_CREATE_RESP: return QStringLiteral("MSG_GROUP_CREATE_RESP");
    case chat::MSG_GROUP_INVITE_REQ: return QStringLiteral("MSG_GROUP_INVITE_REQ");
    case chat::MSG_GROUP_INVITE_RESP: return QStringLiteral("MSG_GROUP_INVITE_RESP");
    case chat::MSG_MARK_READ_REQ: return QStringLiteral("MSG_MARK_READ_REQ");
    case chat::MSG_MARK_READ_RESP: return QStringLiteral("MSG_MARK_READ_RESP");
    case chat::MSG_UNREAD_EVENT: return QStringLiteral("MSG_UNREAD_EVENT");
    case chat::MSG_HEARTBEAT: return QStringLiteral("MSG_HEARTBEAT");
    case chat::MSG_HEARTBEAT_ACK: return QStringLiteral("MSG_HEARTBEAT_ACK");
    case chat::MSG_PROFILE_GET_REQ: return QStringLiteral("MSG_PROFILE_GET_REQ");
    case chat::MSG_PROFILE_GET_RESP: return QStringLiteral("MSG_PROFILE_GET_RESP");
    case chat::MSG_PROFILE_UPDATE_REQ: return QStringLiteral("MSG_PROFILE_UPDATE_REQ");
    case chat::MSG_PROFILE_UPDATE_RESP: return QStringLiteral("MSG_PROFILE_UPDATE_RESP");
    case chat::MSG_AVATAR_UPLOAD_REQ: return QStringLiteral("MSG_AVATAR_UPLOAD_REQ");
    case chat::MSG_AVATAR_UPLOAD_RESP: return QStringLiteral("MSG_AVATAR_UPLOAD_RESP");
    case chat::MSG_ATTACHMENT_UPLOAD_REQ: return QStringLiteral("MSG_ATTACHMENT_UPLOAD_REQ");
    case chat::MSG_ATTACHMENT_UPLOAD_RESP: return QStringLiteral("MSG_ATTACHMENT_UPLOAD_RESP");
    case chat::MSG_PROFILE_EVENT: return QStringLiteral("MSG_PROFILE_EVENT");
    case chat::MSG_GROUP_PROFILE_GET_REQ: return QStringLiteral("MSG_GROUP_PROFILE_GET_REQ");
    case chat::MSG_GROUP_PROFILE_GET_RESP: return QStringLiteral("MSG_GROUP_PROFILE_GET_RESP");
    default:
        return QStringLiteral("MSG_%1").arg(static_cast<int>(type));
    }
}

namespace uiicons {
constexpr const char *kMsgUnused = ":/resouce/msg_unused.png";
constexpr const char *kMsgUsed = ":/resouce/msg_used.png";
constexpr const char *kContactUnused = ":/resouce/contact_unused.png";
constexpr const char *kContactUsed = ":/resouce/contact_used.png";
constexpr const char *kSettingUnused = ":/resouce/setting_unused.png";
constexpr const char *kSettingUsed = ":/resouce/setting_used.png";
constexpr const char *kEmoji = ":/resouce/emoji.png";
constexpr const char *kImage = ":/resouce/image.png";
constexpr const char *kFile = ":/resouce/file.png";
}

struct RichMessagePayload {
    bool valid = false;
    QString msgType;
    QString url;
    QString thumbUrl;
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString localPath;
};

RichMessagePayload parseRichMessagePayload(const QString &content)
{
    RichMessagePayload out;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(content.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return out;
    }

    const QJsonObject obj = doc.object();
    const QString type = obj.value(QStringLiteral("msg_type")).toString().trimmed().toLower();
    if (type != QStringLiteral("image") && type != QStringLiteral("file")) {
        return out;
    }

    out.valid = true;
    out.msgType = type;
    out.url = obj.value(QStringLiteral("url")).toString();
    out.thumbUrl = obj.value(QStringLiteral("thumb_url")).toString(out.url);
    out.fileName = obj.value(QStringLiteral("file_name")).toString();
    out.fileSize = obj.value(QStringLiteral("file_size")).toVariant().toLongLong();
    out.mimeType = obj.value(QStringLiteral("mime_type")).toString();
    out.localPath = obj.value(QStringLiteral("local_path")).toString();
    return out;
}

QString formatFileSizeReadable(qint64 bytes)
{
    if (bytes <= 0) {
        return QStringLiteral("0 B");
    }
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    if (bytes < kb) return QStringLiteral("%1 B").arg(bytes);
    if (bytes < mb) return QStringLiteral("%1 KB").arg(QString::number(bytes / kb, 'f', 1));
    if (bytes < gb) return QStringLiteral("%1 MB").arg(QString::number(bytes / mb, 'f', 1));
    return QStringLiteral("%1 GB").arg(QString::number(bytes / gb, 'f', 1));
}

QString buildRichMessageContent(const QString &msgType, const attachupload::UploadResult &upload)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("msg_type"), msgType);
    obj.insert(QStringLiteral("url"), upload.url);
    obj.insert(QStringLiteral("thumb_url"), upload.thumbUrl);
    obj.insert(QStringLiteral("file_name"), upload.fileName);
    obj.insert(QStringLiteral("file_size"), upload.fileSize);
    obj.insert(QStringLiteral("mime_type"), upload.mimeType);
    obj.insert(QStringLiteral("local_path"), upload.localPath);
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QString previewTextForContent(const QString &content)
{
    const RichMessagePayload rich = parseRichMessagePayload(content);
    if (!rich.valid) {
        return content;
    }
    if (rich.msgType == QStringLiteral("image")) {
        return QStringLiteral("[图片]");
    }
    return QStringLiteral("[文件]");
}

QUrl buildStaticResourceUrl(const QString &raw)
{
    const QString value = raw.trimmed();
    if (value.isEmpty()) {
        return QUrl();
    }

    const QUrl direct(value);
    if (direct.isValid() && !direct.scheme().isEmpty() && direct.scheme() != QStringLiteral("file")) {
        return direct;
    }

    QString path = value;
    if (path.startsWith(QStringLiteral("file:///"), Qt::CaseInsensitive)) {
        const QUrl fileUrl(path);
        path = fileUrl.toLocalFile();
    }

    const QString host = QString::fromUtf8(appcfg::kAvatarHost);
    const int port = appcfg::kAvatarPort;
    if (path.startsWith('/')) {
        return QUrl(QStringLiteral("http://%1:%2%3").arg(host).arg(port).arg(path));
    }
    if (path.contains('/')) {
        return QUrl(QStringLiteral("http://%1:%2/%3").arg(host).arg(port).arg(path));
    }
    return QUrl();
}

QUrl resolveOpenUrlWithFallback(const QString &target)
{
    const QString value = target.trimmed();
    if (value.isEmpty()) {
        return QUrl();
    }

    if (QFile::exists(value)) {
        return QUrl::fromLocalFile(value);
    }

    const QUrl guess = QUrl::fromUserInput(value);
    if (guess.isValid() && guess.scheme() == QStringLiteral("file")) {
        const QString localPath = guess.toLocalFile();
        if (!localPath.isEmpty() && QFile::exists(localPath)) {
            return guess;
        }
        const QUrl fallback = buildStaticResourceUrl(localPath.isEmpty() ? value : localPath);
        if (fallback.isValid()) {
            return fallback;
        }
    }

    if (guess.isValid() && !guess.scheme().isEmpty()) {
        return guess;
    }

    return buildStaticResourceUrl(value);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , rootStack_(nullptr)
    , loginPage_(nullptr)
    , loginNickEdit_(nullptr)
    , mainPage_(nullptr)
    , topBar_(nullptr) // [修改]
    , topAvatarButton_(nullptr)
    , topNickLabel_(nullptr)
    , topSignatureLabel_(nullptr)
    , topSignatureStack_(nullptr)
    , topSignatureEdit_(nullptr)
    , navMessageButton_(nullptr)
    , navContactsButton_(nullptr)
    , navSettingsButton_(nullptr)
    , toolEmojiButton_(nullptr)
    , toolImageButton_(nullptr)
    , toolFileButton_(nullptr)
    , currentNavPage_(NavPage::Message)
    , currentToolButton_(ToolButtonKind::None)
    , statusStack_(nullptr)
    , messageListWidget_(nullptr)
    , contactsListWidget_(nullptr)
    , contactsFriendsButton_(nullptr)
    , contactsGroupsButton_(nullptr)
    , conversationTitleLabel_(nullptr)
    , chatContentStack_(nullptr)
    , chatPage_(nullptr)
    , contactProfilePage_(nullptr)
    , groupProfilePage_(nullptr)
    , contactProfileTitleLabel_(nullptr)
    , contactProfileMetaLabel_(nullptr)
    , contactProfileDetailLabel_(nullptr)
    , contactProfileSendButton_(nullptr)
    , groupProfileTitleLabel_(nullptr)
    , groupProfileMetaLabel_(nullptr)
    , groupProfileDetailLabel_(nullptr)
    , groupProfileSendButton_(nullptr)
    , messageScrollArea_(nullptr)
    , messageListContainer_(nullptr)
    , messageListLayout_(nullptr)
    , inputEdit_(nullptr)
    , imagePreviewList_(nullptr)
    , sendButton_(nullptr)
    , msgSearchEdit_(nullptr)
    , msgAddMenu_(nullptr)
    , conversationSearchKeyword_()
    , settingsDialog_(nullptr)
    , chatSocket_(new QTcpSocket(this))
    , heartbeatTimer_(new QTimer(this))
    , selfAccount_()
    , selfPassword_()
    , selfNickname_()
    , selfSignature_()
    , selfAvatar_()
    , selfAvatarLocalPath_()
    , selfProfile_()
    , pendingProfileUpdate_()
    , pendingAvatarLocalFile_()
    , waitingAvatarUpload_(false)
    , waitingAttachmentUpload_(false)
    , pendingAttachmentConversationId_()
    , pendingAttachmentUpload_()
    , attachmentUploadQueue_()
    , attachmentUploadConversationQueue_()
    , pendingImageUploads_()
    , chatAuthed_(false)
    , lastHeartbeatAckTs_(0)
    , currentConversationId_()
    , syncReceived_(false)
    , selectedContactAccount_()
    , selectedGroupConversationId_()
    , showingGroupContacts_(false)
    , signatureEditPendingCommit_(false)
    , avatarNetworkManager_(new QNetworkAccessManager(this))
    , attachmentDownloadingUrls_()
    , dragging_(false)         // [修改]
    , resizing_(false)         // [修改]
    , activeResizeEdges_(0)    // [修改]
    , resizeBorderWidth_(6)    // [修改] 边缘热区宽度
{
    ui->setupUi(this);
    // [修改] 去掉系统标题栏，使用自定义顶栏
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    setMouseTracking(true);
    auto *rootLayout = new QVBoxLayout(ui->centralwidget);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    rootStack_ = new QStackedWidget(ui->centralwidget);
    rootLayout->addWidget(rootStack_);

    buildMainPage();
    bindSignals();
    populateDemoData();

    rootStack_->setCurrentWidget(mainPage_);
    //rootStack_->setCurrentWidget(loginPage_);

    setWindowTitle("Chat Client");
    setMinimumSize(820, 580);
    resize(950, 675);

    // [增加] 主页面 socket 信号绑定
    connect(chatSocket_, &QTcpSocket::connected, this, &MainWindow::onChatSocketConnected);
    connect(chatSocket_, &QTcpSocket::readyRead, this, &MainWindow::onChatSocketReadyRead);
    connect(chatSocket_, qOverload<QAbstractSocket::SocketError>(&QAbstractSocket::errorOccurred),
            this, &MainWindow::onChatSocketError);

    heartbeatTimer_->setInterval(15000);
    connect(heartbeatTimer_, &QTimer::timeout, this, [this]() {
        if (chatSocket_ == nullptr) {
            return;
        }
        if (chatSocket_->state() != QAbstractSocket::ConnectedState || !chatAuthed_) {
            return;
        }
        sendPacket(chat::MSG_HEARTBEAT, clientproto::buildPayload(clientproto::EmptyReq{}));
    });
}

MainWindow::~MainWindow()
{
    delete ui;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == (messageScrollArea_ != nullptr ? messageScrollArea_->viewport() : nullptr)
        && event != nullptr
        && event->type() == QEvent::Resize) {
        const int viewportWidth = messageScrollArea_->viewport()->width();
        const int lastWidth = messageScrollArea_->viewport()->property("bubble_last_viewport_width").toInt();
        if (viewportWidth != lastWidth) {
            messageScrollArea_->viewport()->setProperty("bubble_last_viewport_width", viewportWidth);
            const bool nearBottom = isMessageViewNearBottom();
            const int prevValue = messageScrollArea_->verticalScrollBar() != nullptr
                                      ? messageScrollArea_->verticalScrollBar()->value()
                                      : 0;
            QTimer::singleShot(0, this, [this, nearBottom, prevValue]() {
                if (currentConversationId_.isEmpty() || messageScrollArea_ == nullptr) {
                    return;
                }
                renderCurrentConversation();
                if (nearBottom) {
                    scrollMessageViewToBottomDeferred();
                } else if (messageScrollArea_->verticalScrollBar() != nullptr) {
                    messageScrollArea_->verticalScrollBar()->setValue(prevValue);
                }
            });
        }
    }

    if (watched == topSignatureEdit_ && event != nullptr) {
        if (event->type() == QEvent::KeyPress) {
            auto *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Escape) {
                cancelSignatureInlineEdit();
                return true;
            }
        }
        if (event->type() == QEvent::FocusOut) {
            if (signatureEditPendingCommit_) {
                commitSignatureInlineEdit();
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    if (currentConversationId_.isEmpty() || messageScrollArea_ == nullptr) {
        return;
    }

    const bool nearBottom = isMessageViewNearBottom();
    int prevValue = 0;
    if (messageScrollArea_->verticalScrollBar() != nullptr) {
        prevValue = messageScrollArea_->verticalScrollBar()->value();
    }

    auto rerenderWithStableWidth = [this, nearBottom, prevValue]() {
        if (currentConversationId_.isEmpty() || messageScrollArea_ == nullptr) {
            return;
        }
        renderCurrentConversation();
        if (nearBottom) {
            scrollMessageViewToBottomDeferred();
        } else if (messageScrollArea_->verticalScrollBar() != nullptr) {
            messageScrollArea_->verticalScrollBar()->setValue(prevValue);
        }
    };

    // First pass on next tick, second pass after splitter/layout settles.
    QTimer::singleShot(0, this, rerenderWithStableWidth);
    QTimer::singleShot(16, this, rerenderWithStableWidth);
}

void MainWindow::setCurrentUser(const UserInfo& user)
{
    // [修改] 保存登录账号供后续协议请求使用
    selfAccount_ = user.account;
    selfPassword_ = user.password;
    selfNickname_ = user.nickName;
    selfSignature_ = user.signature;
    selfAvatar_ = user.avatar;
    selfProfile_.account = selfAccount_;
    selfProfile_.nickname = selfNickname_;
    selfProfile_.signature = selfSignature_;
    selfProfile_.avatarUrl = selfAvatar_;
    selfAvatarLocalPath_.clear();
    if (selfProfile_.gender.isEmpty()) {
        selfProfile_.gender = QStringLiteral("unknown");
    }
    chatAuthed_ = false;
    applySelfProfileToTopBar();

    loadLocalCache();
    refreshContactsList();
    refreshConversationList();

    if (!currentConversationId_.isEmpty() && conversationsById_.contains(currentConversationId_)) {
        // 恢复上次会话时，强制重新进入该会话，确保滚到最新消息
        setCurrentConversation(currentConversationId_);
    } else if (!conversationsById_.isEmpty()) {
        setCurrentConversation(conversationsById_.cbegin().key());
    } else {
        currentConversationId_.clear();
    }

    // [增加] 登录成功后建立/复用 TCP 并拉取主页面快照
    ensureChatSocketConnected();
}

void MainWindow::buildMainPage(){
    mainPage_ = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(mainPage_);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 顶部栏
    topBar_ = new QWidget(mainPage_);
    topBar_->setFixedHeight(40);
    topBar_->setObjectName("topBar");
    topBar_->setStyleSheet("#topBar { background: #e8eef7; }");
    auto *topLayout = new QHBoxLayout(topBar_);
    topLayout->setContentsMargins(8, 6, 8, 6);
    topLayout->setSpacing(8);

    auto *logo = new QLabel("", topBar_);
    logo->setFixedSize(28, 28);
    logo->setAlignment(Qt::AlignCenter);
    logo->setObjectName("logo");
    logo->setStyleSheet("#logo { background: #b0bec5; border-radius: 6px; font-weight: 600; }");
    topLayout->addWidget(logo);

    topAvatarButton_ = new QPushButton(QStringLiteral("?"), topBar_);
    topAvatarButton_->setFixedSize(30, 30);
    topAvatarButton_->setCursor(Qt::PointingHandCursor);
    topAvatarButton_->setObjectName("topAvatarButton");
    topAvatarButton_->setStyleSheet("#topAvatarButton { background: #90caf9; color:white; border:none; border-radius: 15px; padding:0; font-weight:700; }");
    topLayout->addWidget(topAvatarButton_);

    topNickLabel_ = new QLabel("未登录用户", topBar_);
    topNickLabel_->setObjectName("topNickLabel");
    topNickLabel_->setStyleSheet("#topNickLabel { font-size: 15px; font-weight: 600; }");
    topSignatureStack_ = new QStackedWidget(topBar_);
    topSignatureLabel_ = new QPushButton(QStringLiteral("个性签名：这个人很懒，暂未填写。"), topBar_);
    topSignatureLabel_->setObjectName("topSignatureLabel");
    topSignatureLabel_->setCursor(Qt::PointingHandCursor);
    topSignatureLabel_->setStyleSheet("#topSignatureLabel { color: #607d8b; text-align:left; background:transparent; border:none; }");
    topSignatureLabel_->setFixedWidth(80);
    topSignatureEdit_ = new QLineEdit(topBar_);
    topSignatureEdit_->setMaxLength(180);
    topSignatureEdit_->setPlaceholderText(QStringLiteral("编辑个性签名"));
    topSignatureStack_->addWidget(topSignatureLabel_);
    topSignatureStack_->addWidget(topSignatureEdit_);
    topLayout->addWidget(topNickLabel_);
    topLayout->addWidget(topSignatureStack_);

    topLayout->addStretch();

    auto *minBtn = new QPushButton("-", topBar_);
    auto *maxBtn = new QPushButton("□", topBar_);
    auto *closeBtn = new QPushButton("x", topBar_);
    minBtn->setFixedSize(32, 28);
    maxBtn->setFixedSize(32, 28);
    closeBtn->setFixedSize(32, 28);
    topLayout->addWidget(minBtn);
    topLayout->addWidget(maxBtn);
    topLayout->addWidget(closeBtn);

    connect(minBtn, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maxBtn, &QPushButton::clicked, this, [this]() {
        isMaximized() ? showNormal() : showMaximized();
    });
    connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

    mainLayout->addWidget(topBar_);

    // 下半区（三列）
    auto *bottom = new QWidget(mainPage_);
    auto *bottomLayout = new QHBoxLayout(bottom);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(0);

    //导航栏
    auto *navCol = new QWidget(bottom);
    navCol->setFixedWidth(70);
    navCol->setObjectName("navCol");

    auto *navLayout = new QVBoxLayout(navCol);
    navLayout->setContentsMargins(8, 12, 8, 12);
    navLayout->setSpacing(8);

    navMessageButton_ = new QPushButton(navCol);
    navContactsButton_ = new QPushButton(navCol);
    navSettingsButton_ = new QPushButton(navCol);

    navMessageButton_->setObjectName("iconNavButton");
    navContactsButton_->setObjectName("iconNavButton");
    navSettingsButton_->setObjectName("iconNavButton");

    navMessageButton_->setFixedSize(44, 44);
    navContactsButton_->setFixedSize(44, 44);
    navSettingsButton_->setFixedSize(44, 44);

    navMessageButton_->setIconSize(QSize(35, 35));
    navContactsButton_->setIconSize(QSize(35, 35));
    navSettingsButton_->setIconSize(QSize(35, 35));

    navMessageButton_->setText(QString());
    navContactsButton_->setText(QString());
    navSettingsButton_->setText(QString());

    navMessageButton_->setToolTip(QStringLiteral("消息"));
    navContactsButton_->setToolTip(QStringLiteral("联系人"));
    navSettingsButton_->setToolTip(QStringLiteral("设置"));

    navMessageButton_->setCursor(Qt::PointingHandCursor);
    navContactsButton_->setCursor(Qt::PointingHandCursor);
    navSettingsButton_->setCursor(Qt::PointingHandCursor);

    navLayout->addWidget(navMessageButton_);
    navLayout->addWidget(navContactsButton_);
    navLayout->addStretch();
    navLayout->addWidget(navSettingsButton_);

    bottomLayout->addWidget(navCol);

    //第二列和第三列，分割
    auto *bottomSplitter = new QSplitter(Qt::Horizontal, bottom); // [修改]
    bottomSplitter->setChildrenCollapsible(false);
    bottomSplitter->setContentsMargins(0, 0, 0, 0);
    bottomSplitter->setHandleWidth(0); // [修改] 去缝隙
    bottomSplitter->setObjectName("bottomSplitter");
    bottomSplitter->setStyleSheet(
        "QSplitter#bottomSplitter{ margin:0; padding:0; border:none; }"
        "QSplitter#bottomSplitter::handle{ background:transparent; margin:0; padding:0; border:none; }"
        );
    //第二列
    auto* statusCol = new QWidget(bottomSplitter);
    auto* statusLayout = new QVBoxLayout(statusCol);
    statusLayout->setContentsMargins(0,0,0,0);
    statusLayout->setSpacing(0);
    statusCol->setMinimumWidth(180);
    statusCol->setMaximumWidth(290);

    auto *searchRow = new QWidget(statusCol);
    searchRow->setObjectName("searchRow");
    auto *searchLayout = new QHBoxLayout(searchRow);
    searchLayout->setContentsMargins(10,10,10,10);
    searchLayout->setSpacing(0);
    searchRow->setStyleSheet("#searchRow {background:#F5F5F5;"
                             " border-bottom:1px solid #EBEBEB;"
                             "}");
    msgSearchEdit_ = new QLineEdit(statusCol);
    msgSearchEdit_->setFixedHeight(28);
    msgSearchEdit_->setPlaceholderText(QStringLiteral("搜索会话"));
    msgSearchEdit_->setObjectName("msgSearch");
    auto *msgAddBtn = new QPushButton("+", statusCol);
    msgAddBtn->setFixedWidth(28);
    msgAddBtn->setFixedHeight(28);
    msgAddBtn->setObjectName("msgAddBtn");
    msgAddBtn->setStyleSheet("#msgAddBtn { border-radius:10px; }");
    searchLayout->addWidget(msgSearchEdit_, 1);
    searchLayout->addWidget(msgAddBtn);

    msgAddMenu_ = new QMenu(msgAddBtn);
    QAction *addFriendAction = msgAddMenu_->addAction(QStringLiteral("添加好友"));
    QAction *createGroupAction = msgAddMenu_->addAction(QStringLiteral("创建群聊"));

    connect(addFriendAction, &QAction::triggered, this, [this]() {
        bool ok = false;
        const QString account = QInputDialog::getText(
            this,
            QStringLiteral("添加好友"),
            QStringLiteral("好友账号"),
            QLineEdit::Normal,
            QString(),
            &ok).trimmed();
        if (ok && !account.isEmpty()) {
            sendFriendAddReq(account);
        }
    });
    connect(createGroupAction, &QAction::triggered, this, [this]() {
        openCreateGroupDialog();
    });
    connect(msgAddBtn, &QPushButton::clicked, this, [this, msgAddBtn]() {
        if (msgAddMenu_ == nullptr) {
            return;
        }
        const QPoint pop = msgAddBtn->mapToGlobal(QPoint(0, msgAddBtn->height()));
        msgAddMenu_->exec(pop);
    });
    connect(msgSearchEdit_, &QLineEdit::textChanged, this, &MainWindow::applyConversationSearch);

    statusStack_ = new QStackedWidget(statusCol);
    statusStack_->setContentsMargins(0,0,0,0);
    statusStack_->setObjectName("statusStack");
    statusStack_->setStyleSheet("#statusStack { border:none; margin:0; padding:0; }");

    auto *contactsToggleRow = new QWidget(statusCol);
    auto *contactsToggleLayout = new QHBoxLayout(contactsToggleRow);
    contactsToggleLayout->setContentsMargins(10, 6, 10, 6);
    contactsToggleLayout->setSpacing(6);
    contactsFriendsButton_ = new QPushButton(QStringLiteral("好友"), contactsToggleRow);
    contactsGroupsButton_ = new QPushButton(QStringLiteral("群聊"), contactsToggleRow);
    contactsFriendsButton_->setCursor(Qt::PointingHandCursor);
    contactsGroupsButton_->setCursor(Qt::PointingHandCursor);
    contactsFriendsButton_->setFixedHeight(28);
    contactsGroupsButton_->setFixedHeight(28);
    contactsToggleLayout->addWidget(contactsFriendsButton_);
    contactsToggleLayout->addWidget(contactsGroupsButton_);
    contactsToggleRow->setVisible(false);

    messageListWidget_ = new QListWidget(statusStack_);
    messageListWidget_->setSpacing(0);
    messageListWidget_->setObjectName("messageListWidget");
    messageListWidget_->setStyleSheet("#messageListWidget{background:#F5F5F5;}");
    contactsListWidget_ = new QListWidget(statusStack_);
    contactsListWidget_->setSpacing(0);
    contactsListWidget_->setObjectName("contactsListWidget");
    contactsListWidget_->setStyleSheet("#contactsListWidget{background:#F5F5F5;}");
    messageListWidget_->setFrameShape(QFrame::NoFrame);
    contactsListWidget_->setFrameShape(QFrame::NoFrame);

    statusStack_->addWidget(messageListWidget_);
    statusStack_->addWidget(contactsListWidget_);

    statusLayout->addWidget(searchRow);
    statusLayout->addWidget(contactsToggleRow);
    statusLayout->addWidget(statusStack_);
    // 第三列：聊天区/资料区（stack）
    auto *chatCol = new QWidget(bottomSplitter);
    chatCol->setObjectName("chatCol");
    chatCol->setStyleSheet("#chatCol{border-left:1px solid #EBEBEB;}");
    auto *chatColLayout = new QVBoxLayout(chatCol);
    chatColLayout->setContentsMargins(1, 0, 0, 0);
    chatColLayout->setSpacing(0);

    chatContentStack_ = new QStackedWidget(chatCol);
    chatColLayout->addWidget(chatContentStack_);

    chatPage_ = new QWidget(chatContentStack_);
    auto *chatPageLayout = new QVBoxLayout(chatPage_);
    chatPageLayout->setContentsMargins(0, 0, 0, 0);
    chatPageLayout->setSpacing(0);

    auto* conversationTitleRow = new QWidget(chatPage_);
    conversationTitleRow->setObjectName("conversationTitleRow");
    conversationTitleRow->setStyleSheet("#conversationTitleRow{ border-bottom:1px solid #EBEBEB; background:#F5F5F5; }");
    auto* conversationTitleLayout = new QHBoxLayout(conversationTitleRow);
    conversationTitleLayout->setContentsMargins(15,10,10,10);

    conversationTitleLabel_ = new QLabel("请选择一个会话", conversationTitleRow);
    conversationTitleLabel_->setFixedHeight(28);
    conversationTitleLabel_->setObjectName("conversationTitleLabel");
    conversationTitleLabel_->setStyleSheet("#conversationTitleLabel { border: none;font-size: 16px; font-weight: 600; }");
    conversationTitleLayout->addWidget(conversationTitleLabel_);
    chatPageLayout->addWidget(conversationTitleRow);

    auto *chatSplitter = new QSplitter(Qt::Vertical, chatPage_);
    chatSplitter->setObjectName("chatSplitter");
    chatSplitter->setStyleSheet("#chatSplitter {background:#F5F5F5;}");
    chatSplitter->setChildrenCollapsible(false);
    chatSplitter->setHandleWidth(0);

    messageScrollArea_ = new QScrollArea(chatSplitter);
    messageScrollArea_->setFrameShape(QFrame::NoFrame);
    messageScrollArea_->setWidgetResizable(true);
    messageScrollArea_->setObjectName("messageView");
    messageScrollArea_->setStyleSheet("#messageView{ background:#F5F5F5; }");
    messageListContainer_ = new QWidget(messageScrollArea_);
    messageListContainer_->setStyleSheet(QStringLiteral("background:#F5F5F5;"));
    messageListLayout_ = new QVBoxLayout(messageListContainer_);
    messageListLayout_->setContentsMargins(12, 10, 12, 10);
    messageListLayout_->setSpacing(8);
    messageListLayout_->addStretch();
    messageScrollArea_->setWidget(messageListContainer_);
    if (messageScrollArea_->viewport() != nullptr) {
        messageScrollArea_->viewport()->setProperty("bubble_last_viewport_width", messageScrollArea_->viewport()->width());
        messageScrollArea_->viewport()->installEventFilter(this);
    }

    auto *editorPanel = new QWidget(chatSplitter);
    auto *editorLayout = new QVBoxLayout(editorPanel);
    editorPanel->setObjectName("editorPanel");
    editorPanel->setStyleSheet("#editorPanel{background:#F5F5F5;}");
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(0);

    auto *toolRow = new QWidget(editorPanel);
    toolRow->setFixedHeight(40);
    auto *toolLayout = new QHBoxLayout(toolRow);
    toolRow->setObjectName("toolRow");
    toolRow->setStyleSheet("#toolRow {background:#F5F5F5;border-top:1px solid #EBEBEB;}");
    toolLayout->setContentsMargins(10, 0, 0, 0);
    toolLayout->setSpacing(8);

    toolEmojiButton_ = new QPushButton(toolRow);
    toolImageButton_ = new QPushButton(toolRow);
    toolFileButton_ = new QPushButton(toolRow);

    toolEmojiButton_->setObjectName("iconToolButton");
    toolImageButton_->setObjectName("iconToolButton");
    toolFileButton_->setObjectName("iconToolButton");

    toolEmojiButton_->setFixedSize(40, 40);
    toolImageButton_->setFixedSize(40, 40);
    toolFileButton_->setFixedSize(40, 40);

    toolEmojiButton_->setIconSize(QSize(30, 30));
    toolImageButton_->setIconSize(QSize(30, 30));
    toolFileButton_->setIconSize(QSize(30, 30));

    toolEmojiButton_->setText(QString());
    toolImageButton_->setText(QString());
    toolFileButton_->setText(QString());

    toolEmojiButton_->setToolTip(QStringLiteral("表情"));
    toolImageButton_->setToolTip(QStringLiteral("图片"));
    toolFileButton_->setToolTip(QStringLiteral("文件"));

    toolEmojiButton_->setCursor(Qt::PointingHandCursor);
    toolImageButton_->setCursor(Qt::PointingHandCursor);
    toolFileButton_->setCursor(Qt::PointingHandCursor);

    toolLayout->addWidget(toolEmojiButton_, 0, Qt::AlignVCenter);
    toolLayout->addWidget(toolImageButton_, 0, Qt::AlignVCenter);
    toolLayout->addWidget(toolFileButton_, 0, Qt::AlignVCenter);
    toolLayout->addStretch();

    inputEdit_ = new QTextEdit(editorPanel);
    inputEdit_->setFrameShape(QFrame::NoFrame);
    inputEdit_->setObjectName("inputEdit");
    inputEdit_->setStyleSheet("#inputEdit{ padding-left:10;padding-right:10; background:#F5F5F5; }");

    imagePreviewList_ = new QListWidget(editorPanel);
    imagePreviewList_->setFrameShape(QFrame::NoFrame);
    imagePreviewList_->setFlow(QListView::LeftToRight);
    imagePreviewList_->setViewMode(QListView::IconMode);
    imagePreviewList_->setWrapping(false);
    imagePreviewList_->setResizeMode(QListView::Adjust);
    imagePreviewList_->setMovement(QListView::Static);
    imagePreviewList_->setUniformItemSizes(true);
    imagePreviewList_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    imagePreviewList_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    imagePreviewList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    imagePreviewList_->setSpacing(6);
    imagePreviewList_->setIconSize(QSize(48, 48));
    imagePreviewList_->setGridSize(QSize(56, 56));
    imagePreviewList_->setFixedHeight(62);
    imagePreviewList_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    imagePreviewList_->setStyleSheet("QListWidget{ background:#F5F5F5; border-top:1px solid #EBEBEB; border-bottom:1px solid #EBEBEB; }");
    imagePreviewList_->hide();

    editorLayout->addWidget(toolRow);
    editorLayout->addWidget(imagePreviewList_);
    editorLayout->addWidget(inputEdit_,1);

    const int lineHeight = fontMetrics().lineSpacing();
    messageScrollArea_->setMinimumHeight(lineHeight * 15);
    editorPanel->setMinimumHeight(lineHeight * 8);
    inputEdit_->setMinimumHeight(lineHeight * 4);

    chatSplitter->addWidget(messageScrollArea_);
    chatSplitter->addWidget(editorPanel);
    chatSplitter->setStretchFactor(0, 4);
    chatSplitter->setStretchFactor(1, 2);
    chatSplitter->setSizes({460, 180});
    chatPageLayout->addWidget(chatSplitter, 1);

    auto *sendRow = new QWidget(chatPage_);
    auto *sendLayout = new QHBoxLayout(sendRow);
    sendRow->setObjectName("sendRow");
    sendRow->setStyleSheet("#sendRow{background:#F5F5F5;}");
    sendLayout->setContentsMargins(0, 10, 20, 10);
    sendLayout->addStretch();
    sendButton_ = new QPushButton("发送", sendRow);
    sendButton_->setFixedWidth(90);
    sendButton_->setFixedHeight(30);
    sendButton_->setObjectName("sendButton");
    sendLayout->addWidget(sendButton_);
    chatPageLayout->addWidget(sendRow);

    contactProfilePage_ = new QWidget(chatContentStack_);
    auto *contactLayout = new QVBoxLayout(contactProfilePage_);
    contactLayout->setContentsMargins(28, 28, 28, 300);
    contactLayout->setSpacing(12);
    contactProfileTitleLabel_ = new QLabel(QStringLiteral("请选择联系人"), contactProfilePage_);
    contactProfileTitleLabel_->setStyleSheet(QStringLiteral("font-size:22px; font-weight:700; color:#111827;"));
    contactProfileMetaLabel_ = new QLabel(contactProfilePage_);
    contactProfileMetaLabel_->setStyleSheet(QStringLiteral("color:#4B5563;"));
    contactProfileDetailLabel_ = new QLabel(contactProfilePage_);
    contactProfileDetailLabel_->setWordWrap(true);
    contactProfileDetailLabel_->setStyleSheet(QStringLiteral("color:#374151; background:#FFFFFF; border:1px solid #E5E7EB; border-radius:10px; padding:12px;"));
    contactProfileSendButton_ = new QPushButton(QStringLiteral("发消息"), contactProfilePage_);
    contactProfileSendButton_->setObjectName(QStringLiteral("loginButton"));
    contactProfileSendButton_->setFixedHeight(34);
    contactProfileSendButton_->setFixedWidth(130);
    contactLayout->addWidget(contactProfileTitleLabel_);
    contactLayout->addWidget(contactProfileMetaLabel_);
    contactLayout->addWidget(contactProfileDetailLabel_);
    contactLayout->addStretch();
    contactLayout->addWidget(contactProfileSendButton_, 0, Qt::AlignCenter);

    groupProfilePage_ = new QWidget(chatContentStack_);
    auto *groupLayout = new QVBoxLayout(groupProfilePage_);
    groupLayout->setContentsMargins(28, 28, 28, 300);
    groupLayout->setSpacing(12);
    groupProfileTitleLabel_ = new QLabel(QStringLiteral("请选择群聊"), groupProfilePage_);
    groupProfileTitleLabel_->setStyleSheet(QStringLiteral("font-size:22px; font-weight:700; color:#111827;"));
    groupProfileMetaLabel_ = new QLabel(groupProfilePage_);
    groupProfileMetaLabel_->setStyleSheet(QStringLiteral("color:#4B5563;"));
    groupProfileDetailLabel_ = new QLabel(groupProfilePage_);
    groupProfileDetailLabel_->setWordWrap(true);
    groupProfileDetailLabel_->setStyleSheet(QStringLiteral("color:#374151; background:#FFFFFF; border:1px solid #E5E7EB; border-radius:10px; padding:12px;"));
    groupProfileSendButton_ = new QPushButton(QStringLiteral("发消息"), groupProfilePage_);
    groupProfileSendButton_->setObjectName(QStringLiteral("loginButton"));
    groupProfileSendButton_->setFixedHeight(34);
    groupProfileSendButton_->setFixedWidth(130);
    groupLayout->addWidget(groupProfileTitleLabel_);
    groupLayout->addWidget(groupProfileMetaLabel_);
    groupLayout->addWidget(groupProfileDetailLabel_);
    groupLayout->addStretch();
    groupLayout->addWidget(groupProfileSendButton_, 0, Qt::AlignCenter);

    chatContentStack_->addWidget(chatPage_);
    chatContentStack_->addWidget(contactProfilePage_);
    chatContentStack_->addWidget(groupProfilePage_);
    chatContentStack_->setCurrentWidget(chatPage_);

    bottomSplitter->addWidget(statusCol);
    bottomSplitter->addWidget(chatCol);
    bottomSplitter->setStretchFactor(0, 1);
    bottomSplitter->setStretchFactor(1, 3);
    bottomSplitter->setSizes({230, 900});

    bottomLayout->addWidget(bottomSplitter,1);

    mainLayout->addWidget(bottom, 1);
    rootStack_->addWidget(mainPage_);

    initIconButtons();
    updateNavButtonsUi();
    updateToolButtonsUi();
}

void MainWindow::bindSignals(){

    if (topAvatarButton_ != nullptr) {
        connect(topAvatarButton_, &QPushButton::clicked, this, &MainWindow::openProfileEditDialog);
    }
    if (topSignatureLabel_ != nullptr) {
        connect(topSignatureLabel_, &QPushButton::clicked, this, &MainWindow::beginSignatureInlineEdit);
    }
    if (topSignatureEdit_ != nullptr) {
        topSignatureEdit_->installEventFilter(this);
        connect(topSignatureEdit_, &QLineEdit::returnPressed, this, &MainWindow::commitSignatureInlineEdit);
        connect(topSignatureEdit_, &QLineEdit::editingFinished, this, [this]() {
            if (signatureEditPendingCommit_) {
                commitSignatureInlineEdit();
            }
        });
    }

    connect(navMessageButton_, &QPushButton::clicked, this, [this]() {
        currentNavPage_ = NavPage::Message;
        updateNavButtonsUi();
        statusStack_->setCurrentIndex(0);
        if (contactsFriendsButton_ != nullptr && contactsFriendsButton_->parentWidget() != nullptr) {
            contactsFriendsButton_->parentWidget()->setVisible(false);
        }
        if (msgSearchEdit_ != nullptr) {
            msgSearchEdit_->setPlaceholderText(QStringLiteral("搜索会话"));
        }
        if (chatContentStack_ != nullptr && chatPage_ != nullptr) {
            chatContentStack_->setCurrentWidget(chatPage_);
        }
    });
    connect(navContactsButton_, &QPushButton::clicked, this, [this]() {
        currentNavPage_ = NavPage::Contacts;
        updateNavButtonsUi();
        statusStack_->setCurrentIndex(1);
        if (contactsFriendsButton_ != nullptr && contactsFriendsButton_->parentWidget() != nullptr) {
            contactsFriendsButton_->parentWidget()->setVisible(true);
        }
        if (msgSearchEdit_ != nullptr) {
            msgSearchEdit_->setPlaceholderText(QStringLiteral("搜索联系人/群聊"));
        }
        refreshContactsList();
        if (chatContentStack_ != nullptr) {
            chatContentStack_->setCurrentWidget(showingGroupContacts_ ? groupProfilePage_ : contactProfilePage_);
        }
    });
    connect(navSettingsButton_, &QPushButton::clicked, this, &MainWindow::openSettingsDialog);

    if (contactsFriendsButton_ != nullptr) {
        connect(contactsFriendsButton_, &QPushButton::clicked, this, [this]() {
            showingGroupContacts_ = false;
            updateContactsModeButtons();
            refreshContactsList();
            if (chatContentStack_ != nullptr && contactProfilePage_ != nullptr) {
                chatContentStack_->setCurrentWidget(contactProfilePage_);
            }
        });
    }

    if (contactsGroupsButton_ != nullptr) {
        connect(contactsGroupsButton_, &QPushButton::clicked, this, [this]() {
            showingGroupContacts_ = true;
            updateContactsModeButtons();
            refreshContactsList();
            if (chatContentStack_ != nullptr && groupProfilePage_ != nullptr) {
                chatContentStack_->setCurrentWidget(groupProfilePage_);
            }
        });
    }

    connect(messageListWidget_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        // [修改] 会话列表项以 conversation_id 作为主键
        const QString conversationId = item->data(Qt::UserRole).toString();
        if (conversationId.isEmpty()) {
            return;
        }
        setCurrentConversation(conversationId);
    });

    connect(contactsListWidget_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        const QString value = item->data(Qt::UserRole).toString();
        if (value.isEmpty()) {
            return;
        }

        if (showingGroupContacts_) {
            if (chatAuthed_) {
                sendGroupProfileGetReq(value);
            }
            showGroupProfileCard(value);
            if (chatContentStack_ != nullptr && groupProfilePage_ != nullptr) {
                chatContentStack_->setCurrentWidget(groupProfilePage_);
            }
        } else {
            if (chatAuthed_) {
                sendSyncReq();
            }
            showFriendProfileCard(value);
            if (chatContentStack_ != nullptr && contactProfilePage_ != nullptr) {
                chatContentStack_->setCurrentWidget(contactProfilePage_);
            }
        }
    });

    if (contactProfileSendButton_ != nullptr) {
        connect(contactProfileSendButton_, &QPushButton::clicked, this, [this]() {
            if (selectedContactAccount_.isEmpty()) {
                return;
            }
            const QString conversationId = ensureDirectConversationForFriend(selectedContactAccount_);
            if (!conversationId.isEmpty()) {
                currentNavPage_ = NavPage::Message;
                updateNavButtonsUi();
                statusStack_->setCurrentIndex(0);
                if (contactsFriendsButton_ != nullptr && contactsFriendsButton_->parentWidget() != nullptr) {
                    contactsFriendsButton_->parentWidget()->setVisible(false);
                }
                if (chatContentStack_ != nullptr && chatPage_ != nullptr) {
                    chatContentStack_->setCurrentWidget(chatPage_);
                }
                setCurrentConversation(conversationId);
            }
        });
    }

    if (groupProfileSendButton_ != nullptr) {
        connect(groupProfileSendButton_, &QPushButton::clicked, this, [this]() {
            if (selectedGroupConversationId_.isEmpty()) {
                return;
            }
            currentNavPage_ = NavPage::Message;
            updateNavButtonsUi();
            statusStack_->setCurrentIndex(0);
            if (contactsFriendsButton_ != nullptr && contactsFriendsButton_->parentWidget() != nullptr) {
                contactsFriendsButton_->parentWidget()->setVisible(false);
            }
            if (chatContentStack_ != nullptr && chatPage_ != nullptr) {
                chatContentStack_->setCurrentWidget(chatPage_);
            }
            setCurrentConversation(selectedGroupConversationId_);
        });
    }

    connect(sendButton_, &QPushButton::clicked, this, [this]() {
        const QString text = inputEdit_->toPlainText().trimmed(); // [修改] QTextEdit 取值
        if (text.isEmpty() && pendingImageUploads_.isEmpty()) {
            return;
        }

        const QString conversationId = selectedConversationId();
        if (conversationId.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个会话。"));
            return;
        }

        if (!text.isEmpty()) {
            sendChatContent(text, conversationId);
            inputEdit_->clear();
        }

        if (!pendingImageUploads_.isEmpty()) {
            enqueueAttachmentUploads(pendingImageUploads_, conversationId);
            pendingImageUploads_.clear();
            refreshImagePreviewList();
            tryStartNextAttachmentUpload();
        }
    });

    if (toolEmojiButton_ != nullptr) {
        connect(toolEmojiButton_, &QPushButton::clicked, this, [this]() {
            currentToolButton_ = ToolButtonKind::Emoji;
            updateToolButtonsUi();
        });
    }
    if (toolImageButton_ != nullptr) {
        connect(toolImageButton_, &QPushButton::clicked, this, [this]() {
            currentToolButton_ = ToolButtonKind::Image;
            updateToolButtonsUi();
            onToolImageClicked();
        });
    }
    if (toolFileButton_ != nullptr) {
        connect(toolFileButton_, &QPushButton::clicked, this, [this]() {
            currentToolButton_ = ToolButtonKind::File;
            updateToolButtonsUi();
            onToolFileClicked();
        });
    }

    updateContactsModeButtons();
}

void MainWindow::populateDemoData(){

    // [修改] 若已从服务端同步成功，则不再覆盖真实数据
    if (syncReceived_) {
        return;
    }

    // [增加] 演示数据填充到统一状态模型中，便于与真实协议逻辑复用
    conversationsById_.clear();
    friendsByAccount_.clear();
    historyCacheByConversationId_.clear();

    {
        model::ConversationItem c;
        c.conversationId = QStringLiteral("demo_direct_zhangsan");
        c.type = model::ConversationType::Direct;
        c.title = QStringLiteral("张三");
        c.peerAccount = QStringLiteral("zhangsan");
        c.lastContent = QStringLiteral("你好");
        c.unread = 0;
        c.ts = QDateTime::currentSecsSinceEpoch();
        conversationsById_.insert(c.conversationId, c);
    }
    {
        model::ConversationItem c;
        c.conversationId = QStringLiteral("demo_group_dev");
        c.type = model::ConversationType::Group;
        c.title = QStringLiteral("开发讨论组");
        c.lastContent = QStringLiteral("欢迎加入");
        c.unread = 0;
        c.ts = QDateTime::currentSecsSinceEpoch() - 10;
        conversationsById_.insert(c.conversationId, c);
    }

    {
        model::FriendItem f;
        f.account = QStringLiteral("zhangsan");
        f.nickname = QStringLiteral("张三");
        friendsByAccount_.insert(f.account, f);
    }
    {
        model::FriendItem f;
        f.account = QStringLiteral("lisi");
        f.nickname = QStringLiteral("李四");
        friendsByAccount_.insert(f.account, f);
    }

    refreshConversationList();
    refreshContactsList();

    if (!conversationsById_.isEmpty()) {
        setCurrentConversation(conversationsById_.cbegin().key());
    }
    return;

    auto addAvatarItem = [](QListWidget *list, const QString &name, const QString &color) {
        auto *item = new QListWidgetItem(list);
        item->setData(Qt::UserRole, name);
        item->setSizeHint(QSize(100, 48));

        auto *row = new QWidget(list);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(8);

        auto *avatar = new QLabel(row);
        avatar->setFixedSize(32, 32);
        avatar->setObjectName("contactAvatar");
        avatar->setStyleSheet(QString("#contactAvatar { background: %1; border-radius: 16px; }").arg(color));

        auto *nick = new QLabel(name, row);
        nick->setObjectName("contactNickLabel");
        nick->setStyleSheet("#contactNickLabel { font-size: 13px; }");

        layout->addWidget(avatar);
        layout->addWidget(nick, 1);

        list->addItem(item);
        list->setItemWidget(item, row);
    };

    addAvatarItem(messageListWidget_, "产品群聊", "#80cbc4");
    addAvatarItem(messageListWidget_, "开发讨论组", "#a5d6a7");
    addAvatarItem(messageListWidget_, "张三", "#90caf9");
    addAvatarItem(messageListWidget_, "李四", "#ffcc80");

    addAvatarItem(contactsListWidget_, "张三", "#90caf9");
    addAvatarItem(contactsListWidget_, "李四", "#ffcc80");
    addAvatarItem(contactsListWidget_, "王五", "#ce93d8");
    addAvatarItem(contactsListWidget_, "前端组", "#80cbc4");
    addAvatarItem(contactsListWidget_, "后端组", "#a5d6a7");

    if (messageListWidget_->count() > 0) {
        messageListWidget_->setCurrentRow(0);
        conversationTitleLabel_->setText(messageListWidget_->item(0)->text());
    }
}

void MainWindow::openSettingsDialog()
{
    if (settingsDialog_ == nullptr) {
        settingsDialog_ = new QDialog(this);
        settingsDialog_->setWindowTitle("设置");
        settingsDialog_->resize(420, 280);

        auto *layout = new QVBoxLayout(settingsDialog_);
        auto *label = new QLabel("设置页面（占位）\n后续可添加主题、通知、快捷键等选项。", settingsDialog_);
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);

        auto *closeBtn = new QPushButton("关闭", settingsDialog_);
        layout->addWidget(closeBtn, 0, Qt::AlignRight);

        connect(closeBtn, &QPushButton::clicked, settingsDialog_, &QDialog::accept);
    }

    settingsDialog_->show();
    settingsDialog_->raise();
    settingsDialog_->activateWindow();
}

// ==================== [增加] 主页面协议与状态实现 ====================

void MainWindow::ensureChatSocketConnected()
{
    if (chatSocket_ == nullptr) {
        return;
    }

    if (chatSocket_->state() == QAbstractSocket::ConnectedState) {
        if (chatAuthed_) {
            sendSyncReq();
        } else if (!selfAccount_.isEmpty() && !selfPassword_.isEmpty()) {
            clientproto::LoginReq req;
            req.account = selfAccount_;
            req.password = selfPassword_;
            sendPacket(chat::MSG_LOGIN, clientproto::buildPayload(req));
        }
        return;
    }

    if (chatSocket_->state() == QAbstractSocket::ConnectingState) {
        return;
    }

    chatSocket_->abort();
    chatSocket_->connectToHost(appcfg::kServerHost, appcfg::kServerPort);
}

void MainWindow::sendPacket(chat::MsgType type, const QString &payload)
{
    if (chatSocket_ == nullptr) {
        return;
    }

    const bool needsAuth = (type != chat::MSG_LOGIN && type != chat::MSG_HEARTBEAT);
    if (needsAuth && !chatAuthed_) {
        return;
    }

    appendProtocolCaptureLine(QStringLiteral("TX"), type, payload, -1);
    clientproto::sendPacket(chatSocket_, type, payload);
}

void MainWindow::sendSyncReq()
{
    sendPacket(chat::MSG_SYNC_REQ, clientproto::buildPayload(clientproto::EmptyReq{}));
}

void MainWindow::sendHistoryReq(const QString &conversationId, const QString &beforeMessageId, int limit)
{
    clientproto::HistoryReq req;
    req.conversationId = conversationId;
    req.beforeMessageId = beforeMessageId;
    req.limit = limit;
    sendPacket(chat::MSG_HISTORY_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendMarkReadReq(const QString &conversationId)
{
    clientproto::MarkReadReq req;
    req.conversationId = conversationId;
    sendPacket(chat::MSG_MARK_READ_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendFriendAddReq(const QString &friendAccount)
{
    clientproto::FriendAddReq req;
    req.friendAccount = friendAccount;
    sendPacket(chat::MSG_FRIEND_ADD_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendGroupCreateReq(const QString &groupName, const QStringList &accounts)
{
    clientproto::GroupCreateReq req;
    req.groupName = groupName;
    req.accounts = accounts;
    sendPacket(chat::MSG_GROUP_CREATE_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendGroupInviteReq(const QString &conversationId, const QStringList &accounts)
{
    clientproto::GroupInviteReq req;
    req.conversationId = conversationId;
    req.accounts = accounts;
    sendPacket(chat::MSG_GROUP_INVITE_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendProfileGetReq()
{
    sendPacket(chat::MSG_PROFILE_GET_REQ, clientproto::buildPayload(clientproto::ProfileGetReq{}));
}

void MainWindow::sendProfileUpdateReq(const profile::UserProfile &profile)
{
    clientproto::ProfileUpdateReq req;
    req.nickname = profile.nickname;
    req.signature = profile.signature;
    req.avatarUrl = profile.avatarUrl;
    req.gender = profile.gender;
    req.birthday = profile.birthday;
    req.country = profile.country;
    req.province = profile.province;
    req.city = profile.city;
    sendPacket(chat::MSG_PROFILE_UPDATE_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendGroupProfileGetReq(const QString &conversationId)
{
    clientproto::GroupProfileGetReq req;
    req.conversationId = conversationId;
    sendPacket(chat::MSG_GROUP_PROFILE_GET_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendAvatarUploadReq(const QString &localFilePath)
{
    QFile file(localFilePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("头像文件读取失败。"));
        waitingAvatarUpload_ = false;
        pendingAvatarLocalFile_.clear();
        return;
    }

    const QByteArray bytes = file.readAll();
    file.close();
    if (bytes.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("头像文件为空。"));
        waitingAvatarUpload_ = false;
        pendingAvatarLocalFile_.clear();
        return;
    }
    if (bytes.size() > 2 * 1024 * 1024) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("头像文件不能超过2MB。"));
        waitingAvatarUpload_ = false;
        pendingAvatarLocalFile_.clear();
        return;
    }

    QMimeDatabase db;
    const QString mime = db.mimeTypeForFile(localFilePath).name();
    static const QSet<QString> allowed{
        QStringLiteral("image/png"),
        QStringLiteral("image/jpeg"),
        QStringLiteral("image/webp")
    };
    if (!allowed.contains(mime)) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("仅支持 png/jpg/jpeg/webp 格式头像。"));
        waitingAvatarUpload_ = false;
        pendingAvatarLocalFile_.clear();
        return;
    }

    clientproto::AvatarUploadReq req;
    req.fileName = QFileInfo(localFilePath).fileName();
    req.mimeType = mime;
    req.contentBase64 = QString::fromUtf8(bytes.toBase64());
    waitingAvatarUpload_ = true;
    sendPacket(chat::MSG_AVATAR_UPLOAD_REQ, clientproto::buildPayload(req));
}

void MainWindow::sendChatContent(const QString &content, const QString &conversationIdOverride)
{
    const QString conversationId = conversationIdOverride.isEmpty() ? selectedConversationId() : conversationIdOverride;
    if (conversationId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个会话。"));
        return;
    }

    const model::ConversationItem conv = conversationById(conversationId);

    QString payload;
    const RichMessagePayload rich = parseRichMessagePayload(content);
    if (conv.type == model::ConversationType::Group) {
        clientproto::ChatGroupReq req;
        req.conversationId = conversationId;
        req.content = content;
        if (rich.valid) {
            req.msgType = rich.msgType;
            req.fileName = rich.fileName;
            req.fileSize = rich.fileSize;
            req.mimeType = rich.mimeType;
            req.fileUrl = rich.url;
            req.thumbUrl = rich.thumbUrl;
        }
        payload = clientproto::buildPayload(req);
    } else {
        const QString peer = conv.peerAccount;
        if (peer.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("当前会话缺少对端账号，无法发送。"));
            return;
        }
        clientproto::ChatDirectReq req;
        req.peerAccount = peer;
        req.content = content;
        if (rich.valid) {
            req.msgType = rich.msgType;
            req.fileName = rich.fileName;
            req.fileSize = rich.fileSize;
            req.mimeType = rich.mimeType;
            req.fileUrl = rich.url;
            req.thumbUrl = rich.thumbUrl;
        }
        payload = clientproto::buildPayload(req);
    }

    model::MessageItem localMsg;
    localMsg.conversationId = conversationId;
    localMsg.senderAccount = selfAccount_;
    localMsg.senderNickname = QStringLiteral("我");
    localMsg.content = content;
    localMsg.ts = QDateTime::currentSecsSinceEpoch();
    localMsg.outgoing = true;
    localMsg.status = model::MessageStatus::Sending;

    if (rich.valid) {
        localMsg.msgType = (rich.msgType == QStringLiteral("image")) ? model::MessageType::Image : model::MessageType::File;
        localMsg.fileName = rich.fileName;
        localMsg.fileSize = rich.fileSize;
        localMsg.mimeType = rich.mimeType;
        localMsg.localPath = rich.localPath;
        if (localMsg.msgType == model::MessageType::Image) {
            localMsg.imageUrl = rich.url;
            localMsg.thumbUrl = rich.thumbUrl;
        } else {
            localMsg.fileUrl = rich.url;
        }
    }

    auto history = historyCacheByConversationId_.value(conversationId);
    history.push_back(localMsg);
    historyCacheByConversationId_.insert(conversationId, history);

    renderCurrentConversation();
    scrollMessageViewToBottomDeferred();
    updateConversationPreview(conversationId,
                              content,
                              QStringLiteral("我"),
                              QDateTime::currentSecsSinceEpoch(),
                              false);

    sendPacket(chat::MSG_CHAT, payload);
}

void MainWindow::onToolImageClicked()
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        QStringLiteral("选择图片（可多选）"),
        QString(),
        QStringLiteral("图片文件 (*.png *.jpg *.jpeg *.webp *.gif *.bmp)"));
    if (filePaths.isEmpty()) {
        return;
    }

    QStringList failed;
    for (const QString &path : filePaths) {
        const attachupload::UploadResult upload = attachupload::AttachmentUploadService::uploadImage(path);
        if (upload.status == attachupload::UploadTaskStatus::Success) {
            pendingImageUploads_.push_back(upload);
        } else {
            failed.push_back(QFileInfo(path).fileName());
        }
    }

    refreshImagePreviewList();
    if (!failed.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("部分图片添加失败"),
                             QStringLiteral("以下图片未加入发送队列：\n%1").arg(failed.join(QStringLiteral("\n"))));
    }
}

void MainWindow::onToolFileClicked()
{
    const QString conversationId = selectedConversationId();
    if (conversationId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个会话。"));
        return;
    }

    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        QStringLiteral("选择文件（可多选）"),
        QString(),
        QStringLiteral("所有文件 (*)"));
    if (filePaths.isEmpty()) {
        return;
    }

    QList<attachupload::UploadResult> uploads;
    QStringList failed;
    for (const QString &path : filePaths) {
        const attachupload::UploadResult upload = attachupload::AttachmentUploadService::uploadFile(path);
        if (upload.status == attachupload::UploadTaskStatus::Success) {
            uploads.push_back(upload);
        } else {
            failed.push_back(QFileInfo(path).fileName());
        }
    }
    if (uploads.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("上传失败"), QStringLiteral("所选文件都不符合发送要求。"));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("发送文件"));
    dlg.resize(360, 420);
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    const model::ConversationItem conv = conversationById(conversationId);
    const QString targetTitle = conv.title.isEmpty() ? conversationId : conv.title;
    auto *titleLabel = new QLabel(QStringLiteral("发送给 %1").arg(targetTitle), &dlg);
    titleLabel->setStyleSheet(QStringLiteral("font-size:20px; font-weight:600;"));
    layout->addWidget(titleLabel);

    auto *list = new QListWidget(&dlg);
    list->setFrameShape(QFrame::NoFrame);
    list->setSpacing(6);
    for (const auto &u : uploads) {
        auto *item = new QListWidgetItem(list);
        item->setSizeHint(QSize(100, 46));
        auto *row = new QWidget(list);
        auto *rowLayout = new QVBoxLayout(row);
        rowLayout->setContentsMargins(8, 6, 8, 6);
        rowLayout->setSpacing(2);
        auto *name = new QLabel(u.fileName, row);
        name->setStyleSheet(QStringLiteral("font-size:15px;"));
        auto *size = new QLabel(formatFileSizeReadable(u.fileSize), row);
        size->setStyleSheet(QStringLiteral("font-size:12px; color:#6b7280;"));
        rowLayout->addWidget(name);
        rowLayout->addWidget(size);
        list->setItemWidget(item, row);
    }
    layout->addWidget(list, 1);

    auto *sendBtn = new QPushButton(QStringLiteral("发送(%1)").arg(uploads.size()), &dlg);
    sendBtn->setFixedHeight(44);
    sendBtn->setObjectName(QStringLiteral("loginButton"));
    layout->addWidget(sendBtn);

    connect(sendBtn, &QPushButton::clicked, &dlg, [&]() {
        enqueueAttachmentUploads(uploads, conversationId);
        tryStartNextAttachmentUpload();
        dlg.accept();
    });

    dlg.exec();

    if (!failed.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("部分文件添加失败"),
                             QStringLiteral("以下文件未加入发送队列：\n%1").arg(failed.join(QStringLiteral("\n"))));
    }
}

void MainWindow::refreshImagePreviewList()
{
    if (imagePreviewList_ == nullptr) {
        return;
    }

    imagePreviewList_->clear();
    for (const auto &upload : pendingImageUploads_) {
        auto *item = new QListWidgetItem(imagePreviewList_);
        item->setSizeHint(QSize(56, 56));

        auto *label = new QLabel(imagePreviewList_);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet(QStringLiteral("border:1px solid #E5E7EB; border-radius:8px; background:#FFFFFF;"));
        label->setFixedSize(52, 52);

        QPixmap px(upload.localPath);
        if (!px.isNull()) {
            label->setPixmap(px.scaled(50, 50, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        } else {
            label->setText(QStringLiteral("图片"));
        }
        imagePreviewList_->setItemWidget(item, label);
    }

    imagePreviewList_->setVisible(!pendingImageUploads_.isEmpty());
}

void MainWindow::enqueueAttachmentUploads(const QList<attachupload::UploadResult> &uploads, const QString &conversationId)
{
    for (const auto &upload : uploads) {
        attachmentUploadQueue_.push_back(upload);
        attachmentUploadConversationQueue_.push_back(conversationId);
    }
}

void MainWindow::tryStartNextAttachmentUpload()
{
    if (waitingAttachmentUpload_ || attachmentUploadQueue_.isEmpty() || attachmentUploadConversationQueue_.isEmpty()) {
        return;
    }

    pendingAttachmentUpload_ = attachmentUploadQueue_.front();
    attachmentUploadQueue_.pop_front();
    pendingAttachmentConversationId_ = attachmentUploadConversationQueue_.front();
    attachmentUploadConversationQueue_.pop_front();

    clientproto::AttachmentUploadReq req;
    req.msgType = pendingAttachmentUpload_.msgType;
    req.fileName = pendingAttachmentUpload_.fileName;
    req.fileSize = pendingAttachmentUpload_.fileSize;
    req.mimeType = pendingAttachmentUpload_.mimeType;
    req.contentBase64 = pendingAttachmentUpload_.contentBase64;

    waitingAttachmentUpload_ = true;
    sendPacket(chat::MSG_ATTACHMENT_UPLOAD_REQ, clientproto::buildPayload(req));
}

void MainWindow::onChatSocketConnected()
{
    chatAuthed_ = false;
    lastHeartbeatAckTs_ = 0;
    if (heartbeatTimer_ != nullptr) {
        heartbeatTimer_->start();
    }
    if (selfAccount_.isEmpty() || selfPassword_.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("主聊天连接缺少登录凭据。"));
        return;
    }

    clientproto::LoginReq req;
    req.account = selfAccount_;
    req.password = selfPassword_;
    sendPacket(chat::MSG_LOGIN, clientproto::buildPayload(req));
}

void MainWindow::onChatSocketReadyRead()
{
    const QByteArray bytes = chatSocket_->readAll();
    chatInbuf_.insert(chatInbuf_.end(), bytes.begin(), bytes.end());

    while (true) {
        chat::Packet pkt;
        bool fatal = false;
        if (!chat::try_parse_one(chatInbuf_, pkt, fatal)) {
            if (fatal) {
                QMessageBox::warning(this, QStringLiteral("网络错误"), QStringLiteral("收到非法协议数据。"));
                chatInbuf_.clear();
            }
            return;
        }
        appendProtocolCaptureLine(QStringLiteral("RX"), pkt.type, QString::fromUtf8(pkt.payload.c_str(), static_cast<int>(pkt.payload.size())),
                                 static_cast<int>(pkt.payload.size()));
        handlePacket(pkt);
    }
}

void MainWindow::onChatSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    chatAuthed_ = false;
    if (heartbeatTimer_ != nullptr) {
        heartbeatTimer_->stop();
    }
}

void MainWindow::handlePacket(const chat::Packet &pkt)
{
    if (pkt.type == chat::MSG_LOGIN_OK) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        QJsonObject data;
        if (env.valid) {
            if (!env.ok) {
                const QString msg = responseparser::parseErrorMessage(pkt.payload, QStringLiteral("主聊天连接认证失败"));
                QMessageBox::warning(this, QStringLiteral("提示"), msg);
                return;
            }
            data = env.data;
        } else {
            // 兼容旧响应：直接是资料对象
            responseparser::parseJsonObject(pkt.payload, data);
        }

        const QString nick = data.value(QStringLiteral("nickname")).toString();
        const QString sign = data.value(QStringLiteral("signature")).toString();
        const QString avatar = data.value(QStringLiteral("avatar_url"))
                       .toString(data.value(QStringLiteral("avatar")).toString());
        if (!nick.isEmpty()) {
            selfNickname_ = nick;
            if (topNickLabel_ != nullptr) {
                topNickLabel_->setText(selfNickname_);
            }
        }
        if (!sign.isEmpty()) {
            selfSignature_ = sign;
            if (topSignatureLabel_ != nullptr) {
                topSignatureLabel_->setText(selfSignature_);
            }
        }
        if (!avatar.isEmpty()) {
            selfAvatar_ = avatar;
        }

        selfProfile_.account = selfAccount_;
        selfProfile_.nickname = selfNickname_;
        selfProfile_.signature = selfSignature_;
        selfProfile_.avatarUrl = selfAvatar_;
        if (selfProfile_.gender.isEmpty()) {
            selfProfile_.gender = QStringLiteral("unknown");
        }
        const QString localAvatarPath = resolveDisplayAvatarLocalPath();
        if (!localAvatarPath.isEmpty()) {
            selfAvatarLocalPath_ = localAvatarPath;
        }
        applySelfProfileToTopBar();

        chatAuthed_ = true;
        lastHeartbeatAckTs_ = QDateTime::currentSecsSinceEpoch();
        sendSyncReq();
        sendProfileGetReq();
        return;
    }

    if (pkt.type == chat::MSG_LOGIN_ERROR) {
        chatAuthed_ = false;
        if (heartbeatTimer_ != nullptr) {
            heartbeatTimer_->stop();
        }
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        const QString msg = responseparser::parseErrorMessage(pkt.payload, QStringLiteral("主聊天连接认证失败"));
        if (env.valid && env.code == QStringLiteral("LOGIN_REPLACED")) {
            startReloginFlow(msg.isEmpty() ? QStringLiteral("账号已在其他设备登录") : msg);
        } else {
            QMessageBox::warning(this, QStringLiteral("提示"), msg);
        }
        return;
    }

    if (pkt.type == chat::MSG_HEARTBEAT_ACK) {
        lastHeartbeatAckTs_ = QDateTime::currentSecsSinceEpoch();
        return;
    }

    if (pkt.type == chat::MSG_SYNC_RESP) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (env.valid) {
            if (env.ok) {
                handleSyncResp(env.data);
            } else {
                const QString msg = env.message.isEmpty() ? QStringLiteral("同步失败") : env.message;
                statusBar()->showMessage(msg, 4000);
            }
        }
        return;
    }

    if (pkt.type == chat::MSG_HISTORY_RESP) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (env.valid) {
            if (env.ok) {
                handleHistoryResp(env.data);
            } else {
                const QString msg = env.message.isEmpty() ? QStringLiteral("拉取历史失败") : env.message;
                statusBar()->showMessage(msg, 4000);
            }
        }
        return;
    }

    if (pkt.type == chat::MSG_PROFILE_GET_RESP || pkt.type == chat::MSG_PROFILE_UPDATE_RESP) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (!env.valid) {
            return;
        }
        if (!env.ok) {
            const QString msg = env.message.isEmpty() ? QStringLiteral("资料保存失败") : env.message;
            QMessageBox::warning(this, QStringLiteral("提示"), msg);
            applySelfProfileToTopBar();
            return;
        }

        QJsonObject data = env.data;
        if (data.contains(QStringLiteral("profile")) && data.value(QStringLiteral("profile")).isObject()) {
            data = data.value(QStringLiteral("profile")).toObject();
        }
        if (pkt.type == chat::MSG_PROFILE_UPDATE_RESP && data.isEmpty()) {
            data = profile::userProfileToJson(pendingProfileUpdate_);
        }

        const profile::UserProfile incoming = profile::userProfileFromJson(data);
        if (!incoming.nickname.isEmpty()) selfProfile_.nickname = incoming.nickname;
        selfProfile_.signature = incoming.signature;
        if (!incoming.avatarUrl.isEmpty()) selfProfile_.avatarUrl = incoming.avatarUrl;
        if (!incoming.gender.isEmpty()) selfProfile_.gender = incoming.gender;
        selfProfile_.birthday = incoming.birthday;
        selfProfile_.country = incoming.country;
        selfProfile_.province = incoming.province;
        selfProfile_.city = incoming.city;
        selfNickname_ = selfProfile_.nickname;
        selfSignature_ = selfProfile_.signature;
        selfAvatar_ = selfProfile_.avatarUrl;
        const QString localAvatarPath = resolveDisplayAvatarLocalPath();
        if (!localAvatarPath.isEmpty()) {
            selfAvatarLocalPath_ = localAvatarPath;
        } else if (!selfAvatarLocalPath_.isEmpty() && !QFile::exists(selfAvatarLocalPath_)) {
            selfAvatarLocalPath_.clear();
        }
        applySelfProfileToTopBar();
        pendingAvatarLocalFile_.clear();
        waitingAvatarUpload_ = false;
        saveLocalCache();
        return;
    }

    if (pkt.type == chat::MSG_AVATAR_UPLOAD_RESP) {
        waitingAvatarUpload_ = false;
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (!env.valid || !env.ok) {
            const QString msg = env.message.isEmpty() ? QStringLiteral("头像上传失败") : env.message;
            QMessageBox::warning(this, QStringLiteral("提示"), msg);
            pendingAvatarLocalFile_.clear();
            waitingAvatarUpload_ = false;
            // 头像上传失败时，仍提交其它资料字段，避免生日/性别等修改被阻塞。
            sendProfileUpdateReq(pendingProfileUpdate_);
            return;
        }

        QString avatarUrl = env.data.value(QStringLiteral("avatar_url")).toString();
        if (avatarUrl.isEmpty() && env.data.contains(QStringLiteral("data")) && env.data.value(QStringLiteral("data")).isObject()) {
            avatarUrl = env.data.value(QStringLiteral("data")).toObject().value(QStringLiteral("avatar_url")).toString();
        }
        if (avatarUrl.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("头像上传返回数据缺少 avatar_url。"));
            pendingAvatarLocalFile_.clear();
            waitingAvatarUpload_ = false;
            sendProfileUpdateReq(pendingProfileUpdate_);
            return;
        }

        pendingProfileUpdate_.avatarUrl = avatarUrl;
        if (!pendingAvatarLocalFile_.isEmpty() && QFile::exists(pendingAvatarLocalFile_)) {
            selfAvatarLocalPath_ = pendingAvatarLocalFile_;
        }
        pendingAvatarLocalFile_.clear();
        sendProfileUpdateReq(pendingProfileUpdate_);
        return;
    }

    if (pkt.type == chat::MSG_ATTACHMENT_UPLOAD_RESP) {
        waitingAttachmentUpload_ = false;

        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (!env.valid || !env.ok) {
            const QString msg = env.message.isEmpty() ? QStringLiteral("附件上传失败") : env.message;
            QMessageBox::warning(this, QStringLiteral("提示"), msg);
            pendingAttachmentConversationId_.clear();
            pendingAttachmentUpload_ = attachupload::UploadResult();
            tryStartNextAttachmentUpload();
            return;
        }

        QJsonObject data = env.data;
        if (data.contains(QStringLiteral("data")) && data.value(QStringLiteral("data")).isObject()) {
            data = data.value(QStringLiteral("data")).toObject();
        }

        attachupload::UploadResult uploaded = pendingAttachmentUpload_;
        uploaded.msgType = data.value(QStringLiteral("msg_type")).toString(uploaded.msgType);
        uploaded.fileName = data.value(QStringLiteral("file_name")).toString(uploaded.fileName);
        uploaded.fileSize = data.value(QStringLiteral("file_size")).toVariant().toLongLong();
        if (uploaded.fileSize <= 0) {
            uploaded.fileSize = pendingAttachmentUpload_.fileSize;
        }
        uploaded.mimeType = data.value(QStringLiteral("mime_type")).toString(uploaded.mimeType);
        uploaded.url = data.value(QStringLiteral("url")).toString();
        uploaded.thumbUrl = data.value(QStringLiteral("thumb_url")).toString(uploaded.url);

        if (uploaded.url.trimmed().isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("附件上传返回数据缺少 url。"));
            pendingAttachmentConversationId_.clear();
            pendingAttachmentUpload_ = attachupload::UploadResult();
            tryStartNextAttachmentUpload();
            return;
        }

        const QString msgType = uploaded.msgType.trimmed().isEmpty() ? pendingAttachmentUpload_.msgType : uploaded.msgType.trimmed().toLower();
        sendChatContent(buildRichMessageContent(msgType, uploaded), pendingAttachmentConversationId_);

        pendingAttachmentConversationId_.clear();
        pendingAttachmentUpload_ = attachupload::UploadResult();
        tryStartNextAttachmentUpload();
        return;
    }

    if (pkt.type == chat::MSG_GROUP_PROFILE_GET_RESP) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        if (!env.valid || !env.ok) {
            return;
        }
        QJsonObject data = env.data;
        if (data.contains(QStringLiteral("group")) && data.value(QStringLiteral("group")).isObject()) {
            data = data.value(QStringLiteral("group")).toObject();
        }
        const profile::GroupProfile gp = profile::groupProfileFromJson(data);
        if (!gp.conversationId.isEmpty()) {
            groupProfilesByConversationId_.insert(gp.conversationId, gp);
            if (gp.conversationId == selectedGroupConversationId_ && groupProfileMetaLabel_ != nullptr && groupProfileDetailLabel_ != nullptr) {
                groupProfileMetaLabel_->setText(QStringLiteral("会话ID: %1 | 成员数: %2")
                                                    .arg(gp.conversationId)
                                                    .arg(gp.memberCount));
                groupProfileDetailLabel_->setText(QStringLiteral("群描述: %1\n创建时间: %2")
                                                      .arg(gp.description.isEmpty() ? QStringLiteral("暂无描述") : gp.description)
                                                      .arg(formatMessageTime(gp.createdAt)));
            }
        }
        return;
    }

    if (pkt.type == chat::MSG_PROFILE_EVENT) {
        const responseparser::EventEnvelope env = responseparser::parseEventEnvelope(pkt.payload);
        if (env.valid) {
            handleProfileEvent(env.event, env.data);
        }
        return;
    }

    if (pkt.type == chat::MSG_CHAT_EVENT) {
        const responseparser::EventEnvelope env = responseparser::parseEventEnvelope(pkt.payload);
        if (env.valid) {
            handleChatEvent(env.event, env.data);
        } else {
            // 兼容旧服务端直接推送消息对象。
            QJsonObject root;
            if (responseparser::parseJsonObject(pkt.payload, root)) {
                handleChatEvent(QStringLiteral("chat_message"), root);
            }
        }
        return;
    }

    if (pkt.type == chat::MSG_UNREAD_EVENT) {
        const responseparser::EventEnvelope env = responseparser::parseEventEnvelope(pkt.payload);
        if (env.valid) {
            if (env.event == QStringLiteral("conversation_unread_changed")) {
                handleUnreadEvent(env.data);
            }
        } else {
            // 兼容旧格式：若无 envelope 则直接按 data 对象处理。
            QJsonObject root;
            if (responseparser::parseJsonObject(pkt.payload, root)) {
                handleUnreadEvent(root);
            }
        }
        return;
    }

    // [增加] 处理系统提示，避免发送失败等场景静默
    if (pkt.type == chat::MSG_SYS) {
        const responseparser::StandardResponse env = responseparser::parseStandardResponse(pkt.payload);
        const QString text = responseparser::parseErrorMessage(pkt.payload);
        if (env.valid && env.code == QStringLiteral("LOGIN_REPLACED")) {
            startReloginFlow(text.isEmpty() ? QStringLiteral("账号已在其他设备登录") : text);
            return;
        }
        if (!text.isEmpty()) {
            statusBar()->showMessage(text, 4000);
            appendMessageWidget(buildCenteredSystemRow(text, false));
            scrollMessageViewToBottom();
            if (!currentConversationId_.isEmpty()) {
                auto history = historyCacheByConversationId_.value(currentConversationId_);
                for (int i = history.size() - 1; i >= 0; --i) {
                    if (history[i].outgoing && history[i].status == model::MessageStatus::Sending) {
                        history[i].status = model::MessageStatus::Failed;
                        historyCacheByConversationId_.insert(currentConversationId_, history);
                        break;
                    }
                }
                renderCurrentConversation();
            }
            QMessageBox::information(this, QStringLiteral("系统提示"), text);
        }
        return;
    }

    // [增加] 统一处理操作类响应提示
    if (pkt.type == chat::MSG_FRIEND_ADD_RESP ||
        pkt.type == chat::MSG_GROUP_CREATE_RESP ||
        pkt.type == chat::MSG_GROUP_INVITE_RESP ||
        pkt.type == chat::MSG_MARK_READ_RESP) {
        const responseparser::StandardResponse resp = responseparser::parseStandardResponse(pkt.payload);
        if (resp.valid) {
            const QString message = responseparser::parseErrorMessage(pkt.payload);
            if (!resp.ok && !message.isEmpty()) {
                QMessageBox::warning(this, QStringLiteral("提示"), message);
            }

            if (resp.ok) {
                if (pkt.type == chat::MSG_MARK_READ_RESP && !currentConversationId_.isEmpty()) {
                    model::ConversationItem conv = conversationsById_.value(currentConversationId_);
                    if (!conv.conversationId.isEmpty()) {
                        conv.unread = 0;
                        conversationsById_.insert(currentConversationId_, conv);
                        refreshConversationList();
                        saveLocalCache();
                    }
                }

                if (pkt.type == chat::MSG_FRIEND_ADD_RESP ||
                    pkt.type == chat::MSG_GROUP_CREATE_RESP ||
                    pkt.type == chat::MSG_GROUP_INVITE_RESP) {
                    sendSyncReq();
                }
            }
        }
        return;
    }
}

void MainWindow::handleSyncResp(const QJsonObject &root)
{
    syncReceived_ = true;

    // [增加] self 信息
    const QJsonObject self = root.value(QStringLiteral("self")).toObject();
    if (!self.isEmpty()) {
        selfAccount_ = self.value(QStringLiteral("account")).toString(selfAccount_);
        const QString nick = self.value(QStringLiteral("nickname")).toString();
        const QString sign = self.value(QStringLiteral("signature")).toString();
        const QString avatar = self.value(QStringLiteral("avatar_url")).toString(self.value(QStringLiteral("avatar")).toString());
        if (!nick.isEmpty()) {
            selfNickname_ = nick;
        }
        if (!sign.isEmpty()) {
            selfSignature_ = sign;
        }
        if (!avatar.isEmpty()) {
            selfAvatar_ = avatar;
        }
        selfProfile_.account = selfAccount_;
        selfProfile_.nickname = selfNickname_;
        selfProfile_.signature = selfSignature_;
        selfProfile_.avatarUrl = selfAvatar_;
        selfProfile_.gender = self.value(QStringLiteral("gender")).toString(selfProfile_.gender);
        selfProfile_.birthday = self.value(QStringLiteral("birthday")).toString(selfProfile_.birthday);
        selfProfile_.country = self.value(QStringLiteral("country")).toString(selfProfile_.country);
        selfProfile_.province = self.value(QStringLiteral("province")).toString(selfProfile_.province);
        selfProfile_.city = self.value(QStringLiteral("city")).toString(selfProfile_.city);
        const QString localAvatarPath = resolveDisplayAvatarLocalPath();
        if (!localAvatarPath.isEmpty()) {
            selfAvatarLocalPath_ = localAvatarPath;
        } else if (!selfAvatarLocalPath_.isEmpty() && !QFile::exists(selfAvatarLocalPath_)) {
            selfAvatarLocalPath_.clear();
        }
        applySelfProfileToTopBar();
    }

    // [增加] friends
    friendsByAccount_.clear();
    const QJsonArray friends = root.value(QStringLiteral("friends")).toArray();
    for (const QJsonValue &v : friends) {
        if (!v.isObject()) continue;
        const model::FriendItem f = model::friendFromServer(v.toObject());
        const QString account = f.account;
        if (!account.isEmpty()) {
            friendsByAccount_.insert(account, f);
        }
    }

    // [增加] conversations
    conversationsById_.clear();
    const QJsonArray conversations = root.value(QStringLiteral("conversations")).toArray();
    for (const QJsonValue &v : conversations) {
        if (!v.isObject()) continue;
        model::ConversationItem c = model::conversationFromServer(v.toObject());
        if (c.type == model::ConversationType::Direct && c.title.isEmpty()) {
            c.title = c.peerAccount;
        }
        if (c.type == model::ConversationType::Group && c.lastSender.isEmpty()) {
            c.lastSender = QStringLiteral("群成员");
        }
        const QString id = c.conversationId;
        if (!id.isEmpty()) {
            conversationsById_.insert(id, c);
        }
    }

    refreshContactsList();
    refreshConversationList();
    saveLocalCache();

    if (!currentConversationId_.isEmpty() && !conversationsById_.contains(currentConversationId_)) {
        currentConversationId_.clear();
    }

    if (currentConversationId_.isEmpty() && !conversationsById_.isEmpty()) {
        setCurrentConversation(conversationsById_.cbegin().key());
    } else if (!currentConversationId_.isEmpty() && conversationsById_.contains(currentConversationId_)) {
        // 只刷新列表，不强行重绘消息区，避免打断用户刚刚的切换/滚动状态
        refreshConversationList();
    } else {
        renderCurrentConversation();
        scrollMessageViewToBottomDeferred();
    }
}

void MainWindow::handleHistoryResp(const QJsonObject &root)
{
    const QString conversationId = root.value(QStringLiteral("conversation_id")).toVariant().toString();
    if (conversationId.isEmpty()) {
        return;
    }

    QVector<model::MessageItem> msgs;
    const QJsonArray arr = root.value(QStringLiteral("messages")).toArray();
    msgs.reserve(arr.size());
    for (const QJsonValue &v : arr) {
        if (v.isObject()) {
            msgs.push_back(model::messageFromServer(v.toObject()));
        }
    }
    historyCacheByConversationId_.insert(conversationId, msgs);

    if (conversationId == currentConversationId_) {
        renderCurrentConversation();
        scrollMessageViewToBottomDeferred();
    }
}

void MainWindow::handleChatEvent(const QString &eventName, const QJsonObject &root)
{
    if (eventName == QStringLiteral("group_member_added") ||
        eventName == QStringLiteral("group_member_joined")) {
        const QString conversationId = root.value(QStringLiteral("conversation_id")).toVariant().toString();
        if (conversationId.isEmpty()) {
            return;
        }
        QString joinedName;
        const QJsonArray accounts = root.value(QStringLiteral("added_accounts")).toArray();
        if (!accounts.isEmpty()) {
            joinedName = accounts.first().toString();
        }
        if (joinedName.isEmpty()) {
            joinedName = QStringLiteral("新成员");
        }
        const qint64 ts = QDateTime::currentSecsSinceEpoch();
        appendSystemEventMessage(conversationId, QStringLiteral("%1 加入了群聊").arg(joinedName), ts);
        return;
    }

    const QString conversationId = root.value(QStringLiteral("conversation_id")).toVariant().toString();
    if (conversationId.isEmpty()) {
        return;
    }

    auto history = historyCacheByConversationId_.value(conversationId);
    bool confirmed = false;
    for (int i = history.size() - 1; i >= 0; --i) {
        if (history[i].outgoing &&
            history[i].status == model::MessageStatus::Sending &&
            history[i].content == root.value(QStringLiteral("content")).toString()) {
            history[i].status = model::MessageStatus::Sent;
            confirmed = true;
            break;
        }
    }

    model::MessageItem msg = model::messageFromServer(root);
    const bool incoming = (msg.senderAccount != selfAccount_ && !msg.senderAccount.isEmpty());
    if (incoming || !confirmed) {
        history.push_back(msg);
    }
    historyCacheByConversationId_.insert(conversationId, history);

    const QString content = msg.content;
    const qint64 ts = msg.ts;
    const bool increaseUnread = (conversationId != currentConversationId_);
    const QString sender = msg.senderNickname.isEmpty() ? msg.senderAccount : msg.senderNickname;
    updateConversationPreview(conversationId, content, sender, ts, increaseUnread);

    if (conversationId == currentConversationId_) {
        const bool nearBottom = isMessageViewNearBottom();
        const bool selfEcho = (!msg.senderAccount.isEmpty() && msg.senderAccount == selfAccount_);
        int prevValue = 0;
        if (messageScrollArea_ != nullptr && messageScrollArea_->verticalScrollBar() != nullptr) {
            prevValue = messageScrollArea_->verticalScrollBar()->value();
        }
        renderCurrentConversation();
        if (nearBottom || selfEcho) {
            scrollMessageViewToBottomDeferred();
        } else if (messageScrollArea_ != nullptr && messageScrollArea_->verticalScrollBar() != nullptr) {
            messageScrollArea_->verticalScrollBar()->setValue(prevValue);
        }
        sendMarkReadReq(conversationId);
    }
    saveLocalCache();
}

void MainWindow::handleUnreadEvent(const QJsonObject &root)
{
    const QString conversationId = root.value(QStringLiteral("conversation_id")).toVariant().toString();
    if (conversationId.isEmpty()) {
        return;
    }

    model::ConversationItem conv = conversationsById_.value(conversationId);
    if (conv.conversationId.isEmpty()) {
        conv.conversationId = conversationId;
        conv.title = conversationId;
    }

    conv.unread = root.value(QStringLiteral("unread")).toInt(conv.unread);
    if (conversationId == currentConversationId_) {
        conv.unread = 0;
    }

    conversationsById_.insert(conversationId, conv);
    refreshConversationList();
    saveLocalCache();
}

void MainWindow::refreshConversationList()
{
    messageListWidget_->clear();

    QList<model::ConversationItem> list;
    for (auto it = conversationsById_.cbegin(); it != conversationsById_.cend(); ++it) {
        list.push_back(it.value());
    }

    std::sort(list.begin(), list.end(), [](const model::ConversationItem &a, const model::ConversationItem &b) {
        return a.ts > b.ts;
    });

    const QString key = conversationSearchKeyword_.trimmed();

    for (const model::ConversationItem &conv : list) {
        const QString title = conv.title.isEmpty() ? conv.conversationId : conv.title;
        const QString preview = buildConversationPreview(conv);
        if (!key.isEmpty()) {
            QString peerNick;
            if (conv.type == model::ConversationType::Direct && !conv.peerAccount.isEmpty()) {
                const model::FriendItem f = friendsByAccount_.value(conv.peerAccount);
                peerNick = f.nickname;
            }
            const QString candidate = (title + QStringLiteral("\n") + preview + QStringLiteral("\n")
                                       + conv.peerAccount + QStringLiteral("\n") + peerNick).toLower();
            if (!candidate.contains(key.toLower())) {
                continue;
            }
        }

        auto *item = new QListWidgetItem(messageListWidget_);
        item->setData(Qt::UserRole, conv.conversationId);
        item->setSizeHint(QSize(100, 62));
        messageListWidget_->setItemWidget(item, buildConversationItemWidget(conv, messageListWidget_));

        if (!currentConversationId_.isEmpty() && conv.conversationId == currentConversationId_) {
            messageListWidget_->setCurrentItem(item);
        }
    }
}

void MainWindow::refreshContactsList()
{
    updateContactsModeButtons();
    if (showingGroupContacts_) {
        refreshGroupsContactList();
    } else {
        refreshFriendsContactList();
    }
}

void MainWindow::refreshFriendsContactList()
{
    contactsListWidget_->clear();
    QList<model::FriendItem> list;
    for (auto it = friendsByAccount_.cbegin(); it != friendsByAccount_.cend(); ++it) {
        list.push_back(it.value());
    }
    std::sort(list.begin(), list.end(), [](const model::FriendItem &a, const model::FriendItem &b) {
        return a.nickname.toLower() < b.nickname.toLower();
    });

    const QString key = (msgSearchEdit_ == nullptr ? QString() : msgSearchEdit_->text().trimmed().toLower());
    for (const model::FriendItem &f : list) {
        const QString account = f.account;
        if (account.isEmpty()) {
            continue;
        }
        const QString candidate = (f.nickname + QStringLiteral("\n") + account).toLower();
        if (!key.isEmpty() && !candidate.contains(key)) {
            continue;
        }
        auto *item = new QListWidgetItem(contactsListWidget_);
        item->setData(Qt::UserRole, account);
        item->setSizeHint(QSize(100, 56));
        contactsListWidget_->setItemWidget(item, buildContactItemWidget(f, contactsListWidget_));
    }
}

void MainWindow::refreshGroupsContactList()
{
    contactsListWidget_->clear();
    QList<model::ConversationItem> list;
    for (auto it = conversationsById_.cbegin(); it != conversationsById_.cend(); ++it) {
        if (it.value().type == model::ConversationType::Group) {
            list.push_back(it.value());
        }
    }
    std::sort(list.begin(), list.end(), [](const model::ConversationItem &a, const model::ConversationItem &b) {
        return a.title.toLower() < b.title.toLower();
    });

    const QString key = (msgSearchEdit_ == nullptr ? QString() : msgSearchEdit_->text().trimmed().toLower());
    for (const model::ConversationItem &c : list) {
        const QString title = c.title.isEmpty() ? c.conversationId : c.title;
        if (!key.isEmpty() && !title.toLower().contains(key)) {
            continue;
        }
        auto *item = new QListWidgetItem(contactsListWidget_);
        item->setData(Qt::UserRole, c.conversationId);
        item->setSizeHint(QSize(100, 56));
        contactsListWidget_->setItemWidget(item, buildGroupContactItemWidget(c, contactsListWidget_));
    }
}

void MainWindow::updateContactsModeButtons()
{
    if (contactsFriendsButton_ == nullptr || contactsGroupsButton_ == nullptr) {
        return;
    }
    const QString selected = QStringLiteral("background:#FFFFFF; color:#0E7490; border:1px solid #D1D5DB; border-radius:8px;");
    const QString normal = QStringLiteral("background:#EBEBEB; color:#6B7280; border:1px solid transparent; border-radius:8px;");
    contactsFriendsButton_->setStyleSheet(showingGroupContacts_ ? normal : selected);
    contactsGroupsButton_->setStyleSheet(showingGroupContacts_ ? selected : normal);
}

void MainWindow::initIconButtons()
{
    if (navMessageButton_ != nullptr) {
        navMessageButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kMsgUnused)));
    }
    if (navContactsButton_ != nullptr) {
        navContactsButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kContactUnused)));
    }
    if (navSettingsButton_ != nullptr) {
        navSettingsButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kSettingUnused)));
    }

    if (toolEmojiButton_ != nullptr) {
        toolEmojiButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kEmoji)));
    }
    if (toolImageButton_ != nullptr) {
        toolImageButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kImage)));
    }
    if (toolFileButton_ != nullptr) {
        toolFileButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kFile)));
    }
}

void MainWindow::applySelectedButtonStyle(QPushButton *button, bool selected)
{
    Q_UNUSED(selected);
    if (button == nullptr) {
        return;
    }
}

void MainWindow::updateNavButtonsUi()
{
    if (navMessageButton_ == nullptr || navContactsButton_ == nullptr || navSettingsButton_ == nullptr) {
        return;
    }

    const bool isMessage = (currentNavPage_ == NavPage::Message);
    const bool isContacts = (currentNavPage_ == NavPage::Contacts);

    navMessageButton_->setIcon(QIcon(QString::fromUtf8(isMessage ? uiicons::kMsgUsed : uiicons::kMsgUnused)));
    navContactsButton_->setIcon(QIcon(QString::fromUtf8(isContacts ? uiicons::kContactUsed : uiicons::kContactUnused)));
    navSettingsButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kSettingUnused)));

    applySelectedButtonStyle(navMessageButton_, isMessage);
    applySelectedButtonStyle(navContactsButton_, isContacts);
    applySelectedButtonStyle(navSettingsButton_, false);
}

void MainWindow::updateToolButtonsUi()
{
    if (toolEmojiButton_ == nullptr || toolImageButton_ == nullptr || toolFileButton_ == nullptr) {
        return;
    }

    toolEmojiButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kEmoji)));
    toolImageButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kImage)));
    toolFileButton_->setIcon(QIcon(QString::fromUtf8(uiicons::kFile)));

    applySelectedButtonStyle(toolEmojiButton_, currentToolButton_ == ToolButtonKind::Emoji);
    applySelectedButtonStyle(toolImageButton_, currentToolButton_ == ToolButtonKind::Image);
    applySelectedButtonStyle(toolFileButton_, currentToolButton_ == ToolButtonKind::File);
}

void MainWindow::renderCurrentConversation()
{
    clearMessageWidgets();
    if (currentConversationId_.isEmpty()) {
        return;
    }

    const QVector<model::MessageItem> msgs = historyCacheByConversationId_.value(currentConversationId_);
    qint64 lastShownTs = 0;
    for (const model::MessageItem &m : msgs) {
        const qint64 ts = m.ts <= 0 ? QDateTime::currentSecsSinceEpoch() : m.ts;
        if (shouldInsertTimeDivider(lastShownTs, ts)) {
            appendMessageWidget(buildCenteredSystemRow(formatMessageTime(ts), true));
        }

        if (m.kind == model::MessageKind::SystemEvent) {
            const QString text = m.eventText.isEmpty() ? m.content : m.eventText;
            appendMessageWidget(buildCenteredSystemRow(text, false));
        } else {
            const bool outgoing = (m.outgoing || (!selfAccount_.isEmpty() && m.senderAccount == selfAccount_));
            appendMessageWidget(buildUserMessageRow(m, outgoing));
        }

        lastShownTs = ts;
    }
}

void MainWindow::clearMessageWidgets()
{
    if (messageListLayout_ == nullptr) {
        return;
    }
    while (messageListLayout_->count() > 1) {
        QLayoutItem *item = messageListLayout_->takeAt(0);
        if (item == nullptr) {
            continue;
        }
        if (item->widget() != nullptr) {
            delete item->widget();
        }
        delete item;
    }
}

void MainWindow::appendMessageWidget(QWidget *row)
{
    if (messageListLayout_ == nullptr || row == nullptr) {
        return;
    }
    messageListLayout_->insertWidget(messageListLayout_->count() - 1, row);
}

QWidget *MainWindow::buildUserMessageRow(const model::MessageItem &msg, bool outgoing) const
{
    auto *row = new QWidget(messageListContainer_);
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(6, 2, 6, 2);
    rowLayout->setSpacing(8);

    auto *avatar = new QLabel(row);
    avatar->setFixedSize(32, 32);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setStyleSheet(QStringLiteral("border-radius: 16px; background: #D1D5DB; color: white; font-weight: 700;"));

    QString avatarPath;
    QString avatarText;
    if (outgoing) {
        avatarPath = resolveDisplayAvatarLocalPath();
        avatarText = initialsFromName(selfNickname_.isEmpty() ? selfAccount_ : selfNickname_);
    } else {
        avatarPath = resolveAvatarPathForDisplay(msg.senderAvatar);
        avatarText = initialsFromName(msg.senderNickname.isEmpty() ? msg.senderAccount : msg.senderNickname);
    }

    QPixmap avatarPix;
    if (!avatarPath.isEmpty()) {
        avatarPix.load(avatarPath);
    }
    if (!avatarPix.isNull()) {
        avatar->setPixmap(makeCircularPixmap(avatarPix, 32));
        avatar->setText(QString());
        avatar->setStyleSheet(QStringLiteral("border:none; background:transparent;"));
    } else {
        avatar->setText(avatarText);
    }

    auto *textWrap = new QWidget(row);
    textWrap->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *textLayout = new QVBoxLayout(textWrap);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(4);

    auto *nickLabel = new QLabel(textWrap);
    nickLabel->setStyleSheet(QStringLiteral("color:#6B7280; font-size:12px;"));
    nickLabel->setText(outgoing
                           ? QStringLiteral("我")
                           : (msg.senderNickname.isEmpty() ? msg.senderAccount : msg.senderNickname));
    nickLabel->setAlignment(outgoing ? Qt::AlignRight : Qt::AlignLeft);

    const int maxBubbleOuterWidth = 560;
    const int maxTextWidth = maxBubbleOuterWidth;

    textWrap->setMaximumWidth(maxBubbleOuterWidth);

    nickLabel->setMaximumWidth(maxBubbleOuterWidth);
    nickLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);

    textLayout->addWidget(nickLabel, 0, outgoing ? Qt::AlignRight : Qt::AlignLeft);

    const RichMessagePayload rich = parseRichMessagePayload(msg.content);
    if (rich.valid && (rich.msgType == QStringLiteral("image") || rich.msgType == QStringLiteral("file"))) {
        auto *card = new QWidget(textWrap);
        card->setMaximumWidth(maxBubbleOuterWidth);
        card->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
        card->setStyleSheet(outgoing
                                ? QStringLiteral("background:#cde8ff; border-radius:10px; padding:8px;")
                                : QStringLiteral("background:#FFFFFF; border:1px solid #e5e7eb; border-radius:10px; padding:8px;"));

        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(8, 8, 8, 8);
        cardLayout->setSpacing(6);

        if (rich.msgType == QStringLiteral("image")) {
            auto *imagePreview = new QPushButton(card);
            imagePreview->setFlat(true);
            imagePreview->setCheckable(true);
            imagePreview->setAutoExclusive(false);
            imagePreview->setCursor(Qt::PointingHandCursor);
            imagePreview->setFocusPolicy(Qt::StrongFocus);
            imagePreview->setMinimumSize(120, 90);
            imagePreview->setMaximumWidth(maxBubbleOuterWidth - 24);
            imagePreview->setIconSize(QSize(qMax(80, maxBubbleOuterWidth - 24), 220));
            imagePreview->setStyleSheet(QStringLiteral(
                "QPushButton{border:1px solid #D1D5DB; border-radius:8px; background:#FFFFFF; padding:0;}"
                "QPushButton:checked{border:2px solid #3B82F6;}"));
            imagePreview->setContextMenuPolicy(Qt::CustomContextMenu);

            QString previewPath = rich.localPath;
            if (previewPath.isEmpty() || !QFile::exists(previewPath)) {
                const QString remote = rich.thumbUrl.isEmpty() ? rich.url : rich.thumbUrl;
                if (!remote.isEmpty()) {
                    previewPath = resolveAvatarPathForDisplay(remote);
                }
            }

            QPixmap originalPx;
            if (!previewPath.isEmpty()) {
                originalPx.load(previewPath);
                if (!originalPx.isNull()) {
                    const QPixmap shown = originalPx.scaled(maxBubbleOuterWidth - 24, 220, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    imagePreview->setIcon(QIcon(shown));
                    imagePreview->setIconSize(shown.size());
                    imagePreview->setMinimumSize(qMax(120, shown.width() + 8), qMax(90, shown.height() + 8));
                } else {
                    imagePreview->setText(QStringLiteral("[图片] 点击查看"));
                }
            } else {
                imagePreview->setText(QStringLiteral("[图片] 点击查看"));
            }

            QObject::connect(imagePreview, &QPushButton::clicked, card, [this, rich, previewPath]() {
                QString localImage = previewPath;
                if (localImage.isEmpty() || !QFile::exists(localImage)) {
                    const QString remote = rich.url.isEmpty() ? rich.thumbUrl : rich.url;
                    if (!remote.isEmpty()) {
                        localImage = resolveAvatarPathForDisplay(remote);
                    }
                }

                if (!localImage.isEmpty() && QFile::exists(localImage)) {
                    QDialog dlg;
                    dlg.setWindowTitle(QStringLiteral("查看图片"));
                    dlg.resize(860, 620);
                    auto *layout = new QVBoxLayout(&dlg);
                    layout->setContentsMargins(8, 8, 8, 8);
                    auto *image = new QLabel(&dlg);
                    image->setAlignment(Qt::AlignCenter);
                    image->setStyleSheet(QStringLiteral("background:#111827; border-radius:8px;"));
                    const QPixmap px(localImage);
                    image->setPixmap(px.scaled(820, 560, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                    layout->addWidget(image, 1);
                    dlg.exec();
                    return;
                }

                const QUrl url = resolveOpenUrlWithFallback(rich.url.isEmpty() ? rich.thumbUrl : rich.url);
                if (url.isValid()) {
                    QDesktopServices::openUrl(url);
                }
            });

            QObject::connect(imagePreview,
                             &QWidget::customContextMenuRequested,
                             card,
                             [this, imagePreview, rich, originalPx](const QPoint &pos) {
                                 QMenu menu(imagePreview);
                                 QAction *copyImage = menu.addAction(QStringLiteral("复制图片"));
                                 QAction *copyLink = menu.addAction(QStringLiteral("复制图片链接"));
                                 QAction *ret = menu.exec(imagePreview->mapToGlobal(pos));
                                 if (ret == copyImage) {
                                     QPixmap px = originalPx;
                                     if (px.isNull()) {
                                         const QString remote = rich.url.isEmpty() ? rich.thumbUrl : rich.url;
                                         const QString local = resolveAvatarPathForDisplay(remote);
                                         px.load(local);
                                     }
                                     if (!px.isNull()) {
                                         QGuiApplication::clipboard()->setPixmap(px);
                                     }
                                 } else if (ret == copyLink) {
                                     const QString link = rich.url.isEmpty() ? rich.thumbUrl : rich.url;
                                     QGuiApplication::clipboard()->setText(link);
                                 }
                             });

            auto *copyShortcut = new QShortcut(QKeySequence::Copy, imagePreview);
            QObject::connect(copyShortcut, &QShortcut::activated, imagePreview, [this, rich, originalPx]() {
                QPixmap px = originalPx;
                if (px.isNull()) {
                    const QString remote = rich.url.isEmpty() ? rich.thumbUrl : rich.url;
                    const QString local = resolveAvatarPathForDisplay(remote);
                    px.load(local);
                }
                if (!px.isNull()) {
                    QGuiApplication::clipboard()->setPixmap(px);
                    return;
                }
                const QString link = rich.url.isEmpty() ? rich.thumbUrl : rich.url;
                if (!link.isEmpty()) {
                    QGuiApplication::clipboard()->setText(link);
                }
            });

            cardLayout->addWidget(imagePreview);
        } else {
            auto *title = new QLabel(card);
            title->setText(rich.fileName.isEmpty() ? QStringLiteral("文件") : rich.fileName);
            title->setWordWrap(true);
            title->setStyleSheet(QStringLiteral("font-size:13px; color:#111111; font-weight:600;"));

            auto *meta = new QLabel(card);
            const QString metaText = formatFileSizeReadable(rich.fileSize);
            meta->setText(metaText);
            meta->setStyleSheet(QStringLiteral("font-size:12px; color:#6b7280;"));

            auto *openBtn = new QPushButton(QStringLiteral("打开文件"), card);
            openBtn->setCursor(Qt::PointingHandCursor);
            openBtn->setStyleSheet(QStringLiteral("text-align:left; padding:0; color:#2563eb;"));
            QObject::connect(openBtn, &QPushButton::clicked, card, [this, rich]() {
                openFileWithCache(rich.url, rich.localPath, rich.fileName);
            });

            cardLayout->addWidget(title);
            cardLayout->addWidget(meta);
            cardLayout->addWidget(openBtn);
        }

        textLayout->addWidget(card, 0, outgoing ? Qt::AlignRight : Qt::AlignLeft);
    } else {
        auto *bubbleLabel = new SelectableBubbleLabel(textWrap);
        bubbleLabel->setOutgoing(outgoing);

        const QString statusSuffix = messageStatusSuffix(msg.status);
        const QString contentText = msg.content;
        bubbleLabel->setBubbleText(contentText);
        bubbleLabel->setBubbleMaxTextWidth(maxTextWidth);
        bubbleLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        
        textLayout->addWidget(bubbleLabel, 0, outgoing ? Qt::AlignRight : Qt::AlignLeft);
        

        if (!statusSuffix.isEmpty()) {
            auto *statusLabel = new QLabel(statusSuffix, textWrap);
            statusLabel->setStyleSheet(QStringLiteral("font-size:11px; color:#6b7280;"));
            statusLabel->setAlignment(outgoing ? Qt::AlignRight : Qt::AlignLeft);
            statusLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
            statusLabel->setMaximumWidth(maxBubbleOuterWidth);
            textLayout->addWidget(statusLabel, 0, outgoing ? Qt::AlignRight : Qt::AlignLeft);
        }
    }

    if (outgoing) {
        rowLayout->addStretch();
        rowLayout->addWidget(textWrap, 0, Qt::AlignRight | Qt::AlignTop);
        rowLayout->addWidget(avatar, 0, Qt::AlignRight | Qt::AlignTop);
    } else {
        rowLayout->addWidget(avatar, 0, Qt::AlignLeft | Qt::AlignTop);
        rowLayout->addWidget(textWrap, 0, Qt::AlignLeft | Qt::AlignTop);
        rowLayout->addStretch();
    }

    return row;
}

QWidget *MainWindow::buildCenteredSystemRow(const QString &text, bool timeStyle) const
{
    auto *row = new QWidget(messageListContainer_);
    row->setStyleSheet(QStringLiteral("background:transparent;"));
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 2, 0, 2);
    layout->setSpacing(0);

    auto *label = new QLabel(text, row);
    label->setAlignment(Qt::AlignCenter);
    if (timeStyle) {
        label->setStyleSheet(QStringLiteral("font-size:12px; color:#9ca3af;"));
    } else {
        label->setStyleSheet(QStringLiteral("font-size:12px; color:#9ca3af;"));
    }

    layout->addStretch();
    layout->addWidget(label);
    layout->addStretch();
    return row;
}

void MainWindow::appendSystemEventMessage(const QString &conversationId, const QString &text, qint64 ts)
{
    auto history = historyCacheByConversationId_.value(conversationId);
    model::MessageItem evt;
    evt.conversationId = conversationId;
    evt.kind = model::MessageKind::SystemEvent;
    evt.eventName = QStringLiteral("member_joined");
    evt.eventText = text;
    evt.content = text;
    evt.ts = ts;
    history.push_back(evt);
    historyCacheByConversationId_.insert(conversationId, history);

    updateConversationPreview(conversationId, text, QStringLiteral("系统"), ts, conversationId != currentConversationId_);

    if (conversationId == currentConversationId_) {
        renderCurrentConversation();
    }
}

bool MainWindow::shouldInsertTimeDivider(qint64 lastTs, qint64 currentTs) const
{
    if (currentTs <= 0) {
        return false;
    }
    if (lastTs <= 0) {
        return true;
    }
    return (currentTs - lastTs) > 300;
}

QString MainWindow::formatMessageTime(qint64 ts) const
{
    if (ts <= 0) {
        return QString();
    }
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(ts);
    const QDate date = dt.date();
    const QDate today = QDate::currentDate();
    const int days = date.daysTo(today);

    if (days == 0) {
        return dt.toString(QStringLiteral("HH:mm"));
    }
    if (days == 1) {
        return QStringLiteral("昨天 %1").arg(dt.toString(QStringLiteral("HH:mm")));
    }
    if (days >= 2 && days <= 5) {
        static const QStringList weekNames{QStringLiteral("星期一"), QStringLiteral("星期二"), QStringLiteral("星期三"),
                                           QStringLiteral("星期四"), QStringLiteral("星期五"), QStringLiteral("星期六"),
                                           QStringLiteral("星期日")};
        const int idx = qBound(1, static_cast<int>(date.dayOfWeek()), 7) - 1;
        return QStringLiteral("%1 %2").arg(weekNames.at(idx), dt.toString(QStringLiteral("HH:mm")));
    }
    return dt.toString(QStringLiteral("yyyy/MM/dd HH:mm"));
}

bool MainWindow::isMessageViewNearBottom() const
{
    if (messageScrollArea_ == nullptr || messageScrollArea_->verticalScrollBar() == nullptr) {
        return true;
    }
    QScrollBar *bar = messageScrollArea_->verticalScrollBar();
    return (bar->maximum() - bar->value()) <= 60;
}

void MainWindow::scrollMessageViewToBottom()
{
    if (messageScrollArea_ == nullptr || messageScrollArea_->verticalScrollBar() == nullptr) {
        return;
    }
    QScrollBar *bar = messageScrollArea_->verticalScrollBar();
    bar->setValue(bar->maximum());
}

void MainWindow::scrollMessageViewToBottomDeferred()
{
    if (messageScrollArea_ == nullptr) {
        return;
    }

    auto scrollOnce = [this]() {
        if (messageScrollArea_ == nullptr || messageScrollArea_->verticalScrollBar() == nullptr) {
            return;
        }
        QScrollBar *bar = messageScrollArea_->verticalScrollBar();
        bar->setValue(bar->maximum());
    };

    // Some renders/history updates relayout asynchronously; retry a few ticks to ensure final position is bottom.
    QTimer::singleShot(16, this, scrollOnce);
    QTimer::singleShot(50, this, scrollOnce);
}

void MainWindow::setCurrentConversation(const QString &conversationId)
{
    if (conversationId.isEmpty()) {
        return;
    }

    currentConversationId_ = conversationId;

    const model::ConversationItem conv = conversationsById_.value(conversationId);
    const QString title = conv.title.isEmpty() ? conversationId : conv.title;
    if (conversationTitleLabel_ != nullptr) {
        conversationTitleLabel_->setText(title);
    }

    if (chatContentStack_ != nullptr && chatPage_ != nullptr) {
        chatContentStack_->setCurrentWidget(chatPage_);
    }

    if (messageListWidget_ != nullptr) {
        for (int i = 0; i < messageListWidget_->count(); ++i) {
            QListWidgetItem *item = messageListWidget_->item(i);
            if (item != nullptr && item->data(Qt::UserRole).toString() == conversationId) {
                messageListWidget_->setCurrentItem(item);
                break;
            }
        }
    }

    model::ConversationItem updatedConv = conversationsById_.value(conversationId);
    if (!updatedConv.conversationId.isEmpty() && updatedConv.unread != 0) {
        updatedConv.unread = 0;
        conversationsById_.insert(conversationId, updatedConv);
        refreshConversationList();
        saveLocalCache();
    }

    renderCurrentConversation();
    scrollMessageViewToBottomDeferred();

    // 切换会话时拉一次该会话历史
    sendHistoryReq(conversationId);

    // 标记当前会话已读
    sendMarkReadReq(conversationId);
}

void MainWindow::updateConversationPreview(const QString &conversationId,
                                           const QString &content,
                                           const QString &sender,
                                           qint64 ts,
                                           bool increaseUnread)
{
    model::ConversationItem conv = conversationsById_.value(conversationId);
    if (conv.conversationId.isEmpty()) {
        conv.conversationId = conversationId;
        conv.title = conversationId;
        conv.type = model::ConversationType::Direct;
    }

    const QString preview = previewTextForContent(content);
    conv.lastContent = preview;
    if (conv.type == model::ConversationType::Group) {
        conv.previewText = QStringLiteral("%1：%2").arg(sender.isEmpty() ? QStringLiteral("群成员") : sender, preview);
    } else {
        conv.previewText = preview;
    }
    conv.lastSender = sender;
    conv.ts = ts;
    if (increaseUnread) {
        conv.unread += 1;
    } else {
        conv.unread = 0;
    }
    conversationsById_.insert(conversationId, conv);
    refreshConversationList();
    saveLocalCache();
}

QString MainWindow::selectedConversationId() const
{
    return currentConversationId_;
}

model::ConversationItem MainWindow::conversationById(const QString &conversationId) const
{
    return conversationsById_.value(conversationId);
}

QString MainWindow::formatConversationTime(qint64 ts) const
{
    if (ts <= 0) {
        return QString();
    }

    const QDateTime dt = QDateTime::fromSecsSinceEpoch(ts);
    const QDate today = QDate::currentDate();
    const QDate date = dt.date();

    if (date == today) {
        return dt.toString(QStringLiteral("HH:mm"));
    }
    if (date == today.addDays(-1)) {
        return QStringLiteral("昨天");
    }
    if (date.year() == today.year()) {
        return dt.toString(QStringLiteral("MM/dd"));
    }
    return dt.toString(QStringLiteral("yyyy/MM/dd"));
}

QString MainWindow::buildConversationPreview(const model::ConversationItem &conv) const
{
    if (!conv.previewText.isEmpty()) {
        return conv.previewText;
    }
    if (conv.type == model::ConversationType::Group) {
        const QString sender = conv.lastSender.isEmpty() ? QStringLiteral("群成员") : conv.lastSender;
        return QStringLiteral("%1：%2").arg(sender, conv.lastContent);
    }
    return conv.lastContent;
}

QColor MainWindow::colorForKey(const QString &key) const
{
    const QList<QColor> palette{
        QColor(QStringLiteral("#6BA4FF")),
        QColor(QStringLiteral("#4DB6AC")),
        QColor(QStringLiteral("#F7A35C")),
        QColor(QStringLiteral("#E57373")),
        QColor(QStringLiteral("#81C784")),
        QColor(QStringLiteral("#7986CB"))
    };
    uint hash = qHash(key);
    return palette.at(static_cast<int>(hash % static_cast<uint>(palette.size())));
}

QWidget *MainWindow::buildConversationItemWidget(const model::ConversationItem &conv, QWidget *parent) const
{
    auto *root = new QWidget(parent);
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);

    auto *avatar = new QLabel(root);
    avatar->setFixedSize(40, 40);
    avatar->setAlignment(Qt::AlignCenter);
    const QString title = conv.title.isEmpty() ? conv.conversationId : conv.title;
    QString avatarSource = conv.avatar;
    if (avatarSource.isEmpty() && conv.type == model::ConversationType::Direct && !conv.peerAccount.isEmpty()) {
        avatarSource = friendsByAccount_.value(conv.peerAccount).avatar;
    }
    const QString avatarPath = resolveAvatarPathForDisplay(avatarSource);
    if (!avatarPath.isEmpty()) {
        const QPixmap circle = makeCircularPixmap(QPixmap(avatarPath), 40);
        if (!circle.isNull()) {
            avatar->setPixmap(circle);
            avatar->setStyleSheet(QStringLiteral("background:transparent;"));
        } else {
            const QColor avatarColor = colorForKey(conv.avatar.isEmpty() ? title : conv.avatar);
            avatar->setText(initialsFromName(title));
            avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:20px; font-weight:600;")
                                      .arg(avatarColor.name()));
        }
    } else {
        const QColor avatarColor = colorForKey(conv.avatar.isEmpty() ? title : conv.avatar);
        avatar->setText(initialsFromName(title));
        avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:20px; font-weight:600;")
                                  .arg(avatarColor.name()));
    }

    auto *right = new QWidget(root);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(4);

    auto *top = new QWidget(right);
    auto *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);
    auto *titleLabel = new ElidedLabel(title, top);
    titleLabel->setFullText(title);
    titleLabel->setStyleSheet(QStringLiteral("font-weight:600; color:#1f2937;"));
    auto *timeLabel = new QLabel(formatConversationTime(conv.ts), top);
    timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    timeLabel->setStyleSheet(QStringLiteral("color:#9aa3af; font-size:11px;"));
    topLayout->addWidget(titleLabel, 1);
    topLayout->addWidget(timeLabel, 0, Qt::AlignRight);

    auto *bottom = new QWidget(right);
    auto *bottomLayout = new QHBoxLayout(bottom);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(8);
    auto *previewLabel = new ElidedLabel(buildConversationPreview(conv), bottom);
    previewLabel->setFullText(buildConversationPreview(conv));
    previewLabel->setStyleSheet(QStringLiteral("color:#6b7280; font-size:12px;"));
    auto *badgeLabel = new QLabel(bottom);
    badgeLabel->setAlignment(Qt::AlignCenter);
    badgeLabel->setMinimumWidth(20);
    badgeLabel->setFixedHeight(18);
    badgeLabel->setStyleSheet(QStringLiteral("background:#ef4444; color:#F5F5F5; border-radius:9px; font-size:11px; padding:0 6px;"));
    if (conv.unread > 0) {
        badgeLabel->setText(conv.unread > 99 ? QStringLiteral("99+") : QString::number(conv.unread));
    } else {
        badgeLabel->hide();
    }

    bottomLayout->addWidget(previewLabel, 1);
    bottomLayout->addWidget(badgeLabel, 0, Qt::AlignRight);

    rightLayout->addWidget(top);
    rightLayout->addWidget(bottom);

    layout->addWidget(avatar, 0, Qt::AlignTop);
    layout->addWidget(right, 1);
    return root;
}

QWidget *MainWindow::buildContactItemWidget(const model::FriendItem &friendItem, QWidget *parent) const
{
    auto *root = new QWidget(parent);
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);

    const QString nickname = friendItem.nickname.isEmpty() ? friendItem.account : friendItem.nickname;
    auto *avatar = new QLabel(root);
    avatar->setFixedSize(36, 36);
    avatar->setAlignment(Qt::AlignCenter);
    const QString avatarPath = resolveAvatarPathForDisplay(friendItem.avatar);
    if (!avatarPath.isEmpty()) {
        const QPixmap circle = makeCircularPixmap(QPixmap(avatarPath), 36);
        if (!circle.isNull()) {
            avatar->setPixmap(circle);
            avatar->setStyleSheet(QStringLiteral("background:transparent;"));
        } else {
            avatar->setText(initialsFromName(nickname));
            avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:18px; font-weight:600;")
                                      .arg(colorForKey(friendItem.account).name()));
        }
    } else {
        avatar->setText(initialsFromName(nickname));
        avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:18px; font-weight:600;")
                                  .arg(colorForKey(friendItem.account).name()));
    }

    auto *textWrap = new QWidget(root);
    auto *textLayout = new QVBoxLayout(textWrap);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);

    auto *nickLabel = new ElidedLabel(nickname, textWrap);
    nickLabel->setFullText(nickname);
    nickLabel->setStyleSheet(QStringLiteral("font-weight:600; color:#1f2937;"));
    auto *accountLabel = new ElidedLabel(friendItem.account, textWrap);
    accountLabel->setFullText(friendItem.account);
    accountLabel->setStyleSheet(QStringLiteral("font-size:11px; color:#9aa3af;"));

    textLayout->addWidget(nickLabel);
    textLayout->addWidget(accountLabel);

    layout->addWidget(avatar);
    layout->addWidget(textWrap, 1);
    return root;
}

QWidget *MainWindow::buildGroupContactItemWidget(const model::ConversationItem &groupConv, QWidget *parent) const
{
    auto *root = new QWidget(parent);
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);

    const QString title = groupConv.title.isEmpty() ? groupConv.conversationId : groupConv.title;
    auto *avatar = new QLabel(root);
    avatar->setFixedSize(36, 36);
    avatar->setAlignment(Qt::AlignCenter);
    const QString avatarPath = resolveAvatarPathForDisplay(groupConv.avatar);
    if (!avatarPath.isEmpty()) {
        const QPixmap circle = makeCircularPixmap(QPixmap(avatarPath), 36);
        if (!circle.isNull()) {
            avatar->setPixmap(circle);
            avatar->setStyleSheet(QStringLiteral("background:transparent;"));
        } else {
            avatar->setText(initialsFromName(title));
            avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:18px; font-weight:600;")
                                      .arg(colorForKey(groupConv.conversationId).name()));
        }
    } else {
        avatar->setText(initialsFromName(title));
        avatar->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:18px; font-weight:600;")
                                  .arg(colorForKey(groupConv.conversationId).name()));
    }

    auto *textWrap = new QWidget(root);
    auto *textLayout = new QVBoxLayout(textWrap);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);

    auto *nameLabel = new ElidedLabel(title, textWrap);
    nameLabel->setFullText(title);
    nameLabel->setStyleSheet(QStringLiteral("font-weight:600; color:#1f2937;"));
    auto *metaLabel = new ElidedLabel(QStringLiteral("群ID: %1").arg(groupConv.conversationId), textWrap);
    metaLabel->setFullText(metaLabel->text());
    metaLabel->setStyleSheet(QStringLiteral("font-size:11px; color:#9aa3af;"));

    textLayout->addWidget(nameLabel);
    textLayout->addWidget(metaLabel);

    layout->addWidget(avatar);
    layout->addWidget(textWrap, 1);
    return root;
}

void MainWindow::openProfileEditDialog()
{
    profile::UserProfile initial = selfProfile_;
    const QString currentAvatarPath = resolveDisplayAvatarLocalPath();
    ProfileEditDialog dlg(initial, currentAvatarPath, this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    pendingProfileUpdate_ = dlg.resultProfile();
    const QString avatarLocalFile = dlg.selectedAvatarLocalFile();
    if (!avatarLocalFile.isEmpty()) {
        pendingAvatarLocalFile_ = avatarLocalFile;
        sendAvatarUploadReq(avatarLocalFile);
        return;
    }
    sendProfileUpdateReq(pendingProfileUpdate_);
}

void MainWindow::beginSignatureInlineEdit()
{
    if (topSignatureStack_ == nullptr || topSignatureEdit_ == nullptr) {
        return;
    }
    signatureEditPendingCommit_ = true;
    topSignatureEdit_->setText(selfProfile_.signature);
    topSignatureStack_->setCurrentWidget(topSignatureEdit_);
    topSignatureEdit_->setFocus();
    topSignatureEdit_->selectAll();
}

void MainWindow::commitSignatureInlineEdit()
{
    if (topSignatureEdit_ == nullptr) {
        return;
    }
    signatureEditPendingCommit_ = false;
    const QString newSign = topSignatureEdit_->text().trimmed();
    topSignatureStack_->setCurrentWidget(topSignatureLabel_);
    if (newSign == selfProfile_.signature) {
        return;
    }
    profile::UserProfile updated = selfProfile_;
    updated.signature = newSign;
    pendingProfileUpdate_ = updated;
    sendProfileUpdateReq(pendingProfileUpdate_);
}

void MainWindow::cancelSignatureInlineEdit()
{
    signatureEditPendingCommit_ = false;
    if (topSignatureStack_ != nullptr && topSignatureLabel_ != nullptr) {
        topSignatureStack_->setCurrentWidget(topSignatureLabel_);
    }
}

void MainWindow::applySelfProfileToTopBar()
{
    if (topNickLabel_ != nullptr) {
        topNickLabel_->setText(selfProfile_.nickname.isEmpty() ? selfNickname_ : selfProfile_.nickname);
    }
    if (topSignatureLabel_ != nullptr) {
        const QString sign = selfProfile_.signature.trimmed().isEmpty()
                                 ? QStringLiteral("个性签名：这个人很懒，暂未填写。")
                                 : selfProfile_.signature;
        topSignatureLabel_->setText(sign);
    }
    if (topSignatureStack_ != nullptr && topSignatureLabel_ != nullptr) {
        topSignatureStack_->setCurrentWidget(topSignatureLabel_);
    }
    if (topAvatarButton_ != nullptr) {
        const QString avatarPath = resolveDisplayAvatarLocalPath();
        if (!avatarPath.isEmpty() && QFile::exists(avatarPath)) {
            QPixmap px(avatarPath);
            if (!px.isNull()) {
                const QPixmap circle = makeCircularPixmap(px, 30);
                if (!circle.isNull()) {
                    topAvatarButton_->setIcon(QIcon(circle));
                    topAvatarButton_->setIconSize(QSize(30, 30));
                    topAvatarButton_->setText(QString());
                    return;
                }
                topAvatarButton_->setIconSize(QSize(30, 30));
            }
        }
        topAvatarButton_->setIcon(QIcon());
        const QString source = selfProfile_.nickname.isEmpty() ? selfNickname_ : selfProfile_.nickname;
        topAvatarButton_->setText(initialsFromName(source));
    }
}

QUrl MainWindow::avatarFetchUrl(const QString &avatarValue) const
{
    const QString value = avatarValue.trimmed();
    if (value.isEmpty()) {
        return QUrl();
    }
    if (value.startsWith('#')) {
        return QUrl();
    }

    const QUrl direct(value);
    if (direct.isValid() && !direct.scheme().isEmpty()) {
        return direct;
    }

    const QString host = QString::fromUtf8(appcfg::kAvatarHost);
    const int port = appcfg::kAvatarPort;

    if (value.startsWith('/')) {
        return QUrl(QStringLiteral("http://%1:%2%3").arg(host).arg(port).arg(value));
    }

    if (value.contains('/')) {
        return QUrl(QStringLiteral("http://%1:%2/%3").arg(host).arg(port).arg(value));
    }
    return QUrl();
}

QString MainWindow::avatarCacheFilePathForUrl(const QUrl &url) const
{
    if (!url.isValid()) {
        return QString();
    }

    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (cacheRoot.isEmpty()) {
        return QString();
    }
    QDir dir(cacheRoot);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    if (!dir.exists(QStringLiteral("avatar_cache"))) {
        dir.mkpath(QStringLiteral("avatar_cache"));
    }

    QString suffix = QFileInfo(url.path()).suffix().toLower();
    if (suffix.isEmpty()) {
        suffix = QStringLiteral("png");
    }
    const QByteArray hash = QCryptographicHash::hash(url.toString(QUrl::FullyEncoded).toUtf8(),
                                                     QCryptographicHash::Sha1)
                                .toHex();
    return dir.filePath(QStringLiteral("avatar_cache/%1.%2").arg(QString::fromUtf8(hash), suffix));
}

void MainWindow::scheduleAvatarDownload(const QString &avatarValue, const QUrl &url) const
{
    if (avatarNetworkManager_ == nullptr || !url.isValid()) {
        return;
    }
    if (avatarDownloadingKeys_.contains(avatarValue)) {
        return;
    }
    avatarDownloadingKeys_.insert(avatarValue);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("chat-client/1.0"));
    QNetworkReply *reply = avatarNetworkManager_->get(request);
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, avatarValue, url]() {
        MainWindow *self = const_cast<MainWindow *>(this);
        avatarDownloadingKeys_.remove(avatarValue);

        const QByteArray bytes = reply->readAll();
        const bool ok = (reply->error() == QNetworkReply::NoError) && !bytes.isEmpty();
        if (ok) {
            const QString cachePath = avatarCacheFilePathForUrl(url);
            if (!cachePath.isEmpty()) {
                QSaveFile out(cachePath);
                if (out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit()) {
                    avatarResolvedPathByKey_.insert(avatarValue, cachePath);
                    if (avatarValue == selfProfile_.avatarUrl) {
                        self->selfAvatarLocalPath_ = cachePath;
                    }
                    self->applySelfProfileToTopBar();
                    self->refreshConversationList();
                    self->refreshContactsList();
                    if (!self->currentConversationId_.isEmpty()) {
                        self->renderCurrentConversation();
                    }
                    if (!self->selectedContactAccount_.isEmpty()) {
                        self->showFriendProfileCard(self->selectedContactAccount_);
                    }
                    self->saveLocalCache();
                    self->appendProtocolCaptureLine(
                        QStringLiteral("AVATAR"),
                        chat::MSG_AVATAR_UPLOAD_RESP,
                        QStringLiteral("download_ok url=%1 cache=%2 bytes=%3")
                            .arg(url.toString(QUrl::FullyEncoded), cachePath)
                            .arg(bytes.size()),
                        bytes.size());
                }
            }
        } else {
            self->appendProtocolCaptureLine(
                QStringLiteral("AVATAR"),
                chat::MSG_AVATAR_UPLOAD_RESP,
                QStringLiteral("download_failed url=%1 error=%2")
                    .arg(url.toString(QUrl::FullyEncoded), reply->errorString()),
                bytes.size());
        }
        reply->deleteLater();
    });
}

QUrl MainWindow::attachmentFetchUrl(const QString &fileValue) const
{
    const QString value = fileValue.trimmed();
    if (value.isEmpty()) {
        return QUrl();
    }

    const QUrl direct(value);
    if (direct.isValid() && !direct.scheme().isEmpty() && direct.scheme() != QStringLiteral("file")) {
        return direct;
    }

    QString path = value;
    if (path.startsWith(QStringLiteral("file:///"), Qt::CaseInsensitive)) {
        const QUrl fileUrl(path);
        const QString localLike = fileUrl.toLocalFile();
        if (!localLike.isEmpty() && QFile::exists(localLike)) {
            return QUrl::fromLocalFile(localLike);
        }
        path = localLike.isEmpty() ? path : localLike;
    }

    const QString host = QString::fromUtf8(appcfg::kAvatarHost);
    const int port = appcfg::kAvatarPort;
    if (path.startsWith('/')) {
        return QUrl(QStringLiteral("http://%1:%2%3").arg(host).arg(port).arg(path));
    }
    if (path.contains('/')) {
        return QUrl(QStringLiteral("http://%1:%2/%3").arg(host).arg(port).arg(path));
    }

    return QUrl();
}

QString MainWindow::attachmentCacheFilePathForUrl(const QUrl &url, const QString &fileNameHint) const
{
    if (!url.isValid()) {
        return QString();
    }

    QString accountDirName = selfAccount_.trimmed();
    if (accountDirName.isEmpty()) {
        accountDirName = QStringLiteral("anonymous");
    }
    const QString badPathChars = QStringLiteral("\\\\/:*?\"<>|");
    for (const QChar ch : badPathChars) {
        accountDirName.replace(ch, QChar('_'));
    }

    const QString cacheRoot = QCoreApplication::applicationDirPath()
                              + QStringLiteral("/cache/%1_cache").arg(accountDirName);
    QDir rootDir(cacheRoot);
    if (!rootDir.exists() && !rootDir.mkpath(QStringLiteral("."))) {
        return QString();
    }

    const QByteArray hash = QCryptographicHash::hash(
                                 url.toString(QUrl::FullyEncoded).toUtf8(),
                                 QCryptographicHash::Sha1)
                                 .toHex();
    const QString hashDirName = QString::fromUtf8(hash);
    const QString hashDirPath = rootDir.filePath(hashDirName);
    QDir hashDir(hashDirPath);
    if (!hashDir.exists() && !rootDir.mkpath(hashDirName)) {
        return QString();
    }

    QString realFileName = QFileInfo(fileNameHint).fileName();
    if (realFileName.isEmpty()) {
        realFileName = QFileInfo(url.path()).fileName();
    }
    if (realFileName.isEmpty()) {
        realFileName = QStringLiteral("file");
    }

    const QString badChars = QStringLiteral("\\\\/:*?\"<>|");
    for (const QChar ch : badChars) {
        realFileName.replace(ch, QChar('_'));
    }

    QString suffix = QFileInfo(realFileName).suffix().toLower();
    if (suffix.isEmpty()) {
        suffix = QFileInfo(url.path()).suffix().toLower();
    }
    if (suffix.isEmpty()) {
        suffix = QFileInfo(fileNameHint).suffix().toLower();
    }
    if (suffix.isEmpty()) {
        suffix = QStringLiteral("bin");
    }
    if (QFileInfo(realFileName).suffix().isEmpty()) {
        realFileName += QStringLiteral(".") + suffix;
    }

    return hashDir.filePath(realFileName);
}

void MainWindow::openFileWithCache(const QString &remoteValue,
                                   const QString &localPath,
                                   const QString &fileNameHint) const
{
    MainWindow *self = const_cast<MainWindow *>(this);

    if (!localPath.trimmed().isEmpty() && QFile::exists(localPath)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(localPath));
        return;
    }

    const QUrl fetchUrl = attachmentFetchUrl(remoteValue);
    if (!fetchUrl.isValid()) {
        QMessageBox::warning(self, QStringLiteral("提示"), QStringLiteral("文件地址无效，无法下载。"));
        return;
    }

    if (fetchUrl.scheme() == QStringLiteral("file")) {
        const QString candidate = fetchUrl.toLocalFile();
        if (!candidate.isEmpty() && QFile::exists(candidate)) {
            QDesktopServices::openUrl(fetchUrl);
            return;
        }
        QMessageBox::warning(self, QStringLiteral("提示"), QStringLiteral("本地文件不存在，无法打开。"));
        return;
    }

    const QString cachePath = attachmentCacheFilePathForUrl(fetchUrl, fileNameHint);
    if (cachePath.isEmpty()) {
        QMessageBox::warning(self, QStringLiteral("提示"), QStringLiteral("无法创建文件缓存路径。"));
        return;
    }

    if (QFile::exists(cachePath)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(cachePath));
        return;
    }

    if (avatarNetworkManager_ == nullptr) {
        QMessageBox::warning(self, QStringLiteral("提示"), QStringLiteral("下载器不可用。"));
        return;
    }

    const QString key = fetchUrl.toString(QUrl::FullyEncoded);
    if (attachmentDownloadingUrls_.contains(key)) {
        QMessageBox::information(self, QStringLiteral("提示"), QStringLiteral("文件正在下载，请稍候。"));
        return;
    }
    attachmentDownloadingUrls_.insert(key);

    QNetworkRequest request(fetchUrl);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("chat-client/1.0"));
    QNetworkReply *reply = avatarNetworkManager_->get(request);
    QObject::connect(reply, &QNetworkReply::finished, self, [this, reply, cachePath, key, fetchUrl]() {
        MainWindow *owner = const_cast<MainWindow *>(this);
        attachmentDownloadingUrls_.remove(key);

        const QByteArray bytes = reply->readAll();
        const bool ok = (reply->error() == QNetworkReply::NoError) && !bytes.isEmpty();
        if (!ok) {
            QMessageBox::warning(owner,
                                 QStringLiteral("下载失败"),
                                 QStringLiteral("文件下载失败：%1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        QSaveFile out(cachePath);
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
            QMessageBox::warning(owner,
                                 QStringLiteral("保存失败"),
                                 QStringLiteral("文件已下载，但保存到缓存失败。"));
            reply->deleteLater();
            return;
        }

        QDesktopServices::openUrl(QUrl::fromLocalFile(cachePath));
        appendProtocolCaptureLine(
            QStringLiteral("ATTACH"),
            chat::MSG_ATTACHMENT_UPLOAD_RESP,
            QStringLiteral("download_ok url=%1 cache=%2 bytes=%3")
                .arg(fetchUrl.toString(QUrl::FullyEncoded), cachePath)
                .arg(bytes.size()),
            bytes.size());
        reply->deleteLater();
    });
}

QString MainWindow::protocolCaptureFilePath() const
{
    const QString account = selfAccount_.trimmed().isEmpty() ? QStringLiteral("anonymous") : selfAccount_.trimmed();
    QString accountSafe = account;
    const QString badChars = QStringLiteral("\\\\/:*?\"<>|");
    for (const QChar ch : badChars) {
        accountSafe.replace(ch, QChar('_'));
    }

    const QString dirPath = QCoreApplication::applicationDirPath() + QStringLiteral("/capture");
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    return dir.filePath(QStringLiteral("%1_protocol_capture.log").arg(accountSafe));
}

QString MainWindow::sanitizePayloadForCapture(const QString &payload) const
{
    const QString text = payload.trimmed();
    if (text.isEmpty()) {
        return QStringLiteral("{}");
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &err);
    if (err.error == QJsonParseError::NoError) {
        auto stripLarge = [](QJsonValue value, const auto &selfRef) -> QJsonValue {
            if (value.isObject()) {
                QJsonObject obj = value.toObject();
                for (auto it = obj.begin(); it != obj.end(); ++it) {
                    if (it.key() == QStringLiteral("content_base64") && it.value().isString()) {
                        const QString base64 = it.value().toString();
                        it.value() = QStringLiteral("<base64:%1 chars>").arg(base64.size());
                    } else {
                        it.value() = selfRef(it.value(), selfRef);
                    }
                }
                return obj;
            }
            if (value.isArray()) {
                QJsonArray arr = value.toArray();
                for (int i = 0; i < arr.size(); ++i) {
                    arr[i] = selfRef(arr[i], selfRef);
                }
                return arr;
            }
            return value;
        };

        QJsonValue root;
        if (doc.isObject()) {
            root = doc.object();
        } else if (doc.isArray()) {
            root = doc.array();
        }
        root = stripLarge(root, stripLarge);
        if (root.isObject()) {
            return QString::fromUtf8(QJsonDocument(root.toObject()).toJson(QJsonDocument::Compact));
        }
        if (root.isArray()) {
            return QString::fromUtf8(QJsonDocument(root.toArray()).toJson(QJsonDocument::Compact));
        }
    }

    QString out = text;
    if (out.size() > 2000) {
        out = out.left(2000) + QStringLiteral("...(truncated)");
    }
    return out;
}

void MainWindow::appendProtocolCaptureLine(const QString &direction,
                                           chat::MsgType type,
                                           const QString &payload,
                                           int frameBytes) const
{
    QFile file(protocolCaptureFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return;
    }
    QTextStream ts(&file);
    ts.setEncoding(QStringConverter::Utf8);
    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    const QByteArray utf8 = payload.toUtf8();
    const int payloadBytes = static_cast<int>(utf8.size());
    ts << now
       << " [" << direction << "] "
       << msgTypeToString(type)
       << " payload_bytes=" << payloadBytes;
    if (frameBytes >= 0) {
        ts << " frame_bytes=" << frameBytes;
    }
    ts << " payload=" << sanitizePayloadForCapture(payload) << "\n";
    ts.flush();
    file.close();
}

QString MainWindow::resolveAvatarPathForDisplay(const QString &avatarValue) const
{
    const QString value = avatarValue.trimmed();
    if (value.isEmpty()) {
        return QString();
    }

    const QString cached = avatarResolvedPathByKey_.value(value);
    if (!cached.isEmpty() && QFile::exists(cached)) {
        return cached;
    }

    const QString localPath = resolveAvatarLocalPathGeneric(value);
    if (!localPath.isEmpty()) {
        avatarResolvedPathByKey_.insert(value, localPath);
        return localPath;
    }

    const QUrl url = avatarFetchUrl(value);
    if (!url.isValid()) {
        return QString();
    }

    const QString cachePath = avatarCacheFilePathForUrl(url);
    if (!cachePath.isEmpty() && QFile::exists(cachePath)) {
        avatarResolvedPathByKey_.insert(value, cachePath);
        return cachePath;
    }

    scheduleAvatarDownload(value, url);
    return QString();
}

QString MainWindow::resolveDisplayAvatarLocalPath() const
{
    if (!selfAvatarLocalPath_.trimmed().isEmpty() && QFile::exists(selfAvatarLocalPath_.trimmed())) {
        return selfAvatarLocalPath_.trimmed();
    }

    const QString avatarUrl = selfProfile_.avatarUrl.trimmed();
    if (!avatarUrl.isEmpty()) {
        const QString path = resolveAvatarPathForDisplay(avatarUrl);
        if (!path.isEmpty()) {
            return path;
        }
    }
    return QString();
}

void MainWindow::startReloginFlow(const QString &message)
{
    QMessageBox::information(this,
                             QStringLiteral("账号状态"),
                             message.isEmpty() ? QStringLiteral("账号已在其他设备登录") : message);

    if (heartbeatTimer_ != nullptr) {
        heartbeatTimer_->stop();
    }
    if (chatSocket_ != nullptr) {
        chatSocket_->abort();
    }
    chatAuthed_ = false;

    this->close();

    UserInfo nextUser;
    bool loginOk = false;
    LoginWindow login(nullptr);
    QObject::connect(&login, &LoginWindow::loginSuccess, &login, [&](const UserInfo &u) {
        nextUser = u;
        loginOk = true;
    });

    if (login.exec() != QDialog::Accepted || !loginOk) {
        QCoreApplication::quit();
        return;
    }

    setCurrentUser(nextUser);
    this->show();
    this->raise();
    this->activateWindow();
}

QString MainWindow::ensureDirectConversationForFriend(const QString &friendAccount)
{
    for (auto it = conversationsById_.cbegin(); it != conversationsById_.cend(); ++it) {
        const model::ConversationItem &conv = it.value();
        if (conv.type == model::ConversationType::Direct && conv.peerAccount == friendAccount) {
            return conv.conversationId;
        }
    }

    model::ConversationItem conv;
    conv.conversationId = QStringLiteral("direct_%1").arg(friendAccount);
    conv.type = model::ConversationType::Direct;
    conv.peerAccount = friendAccount;
    conv.title = friendsByAccount_.value(friendAccount).nickname;
    if (conv.title.isEmpty()) {
        conv.title = friendAccount;
    }
    conv.ts = QDateTime::currentSecsSinceEpoch();
    conversationsById_.insert(conv.conversationId, conv);
    refreshConversationList();
    saveLocalCache();
    return conv.conversationId;
}

void MainWindow::showFriendProfileCard(const QString &friendAccount)
{
    selectedContactAccount_ = friendAccount;
    const model::FriendItem f = friendsByAccount_.value(friendAccount);
    const QString nick = f.nickname.isEmpty() ? friendAccount : f.nickname;
    const QString genderText = (f.gender == QStringLiteral("male"))
                                   ? QStringLiteral("男")
                                   : (f.gender == QStringLiteral("female") ? QStringLiteral("女") : QStringLiteral("未知"));
    const QString region = QStringList{f.country, f.province, f.city}.join(QStringLiteral(" ")).trimmed();
    const QString birth = f.birthday.trimmed().isEmpty() ? QStringLiteral("未设置") : f.birthday.trimmed();
    const QString sign = f.signature.trimmed().isEmpty() ? QStringLiteral("这个人很神秘，暂未填写。") : f.signature.trimmed();
    int age = -1;
    const QDate birthDate = QDate::fromString(f.birthday, QStringLiteral("yyyy-MM-dd"));
    if (birthDate.isValid()) {
        age = birthDate.daysTo(QDate::currentDate()) / 365;
    }

    if (contactProfileTitleLabel_ != nullptr) {
        contactProfileTitleLabel_->setText(nick);
    }
    if (contactProfileMetaLabel_ != nullptr) {
        contactProfileMetaLabel_->setText(QStringLiteral("账号: %1 | 性别: %2 | 年龄: %3")
                                              .arg(friendAccount, genderText, age > 0 ? QString::number(age) : QStringLiteral("未知")));
    }
    if (contactProfileDetailLabel_ != nullptr) {
        contactProfileDetailLabel_->setText(QStringLiteral("生日: %1\n地区: %2\n个签: %3")
                                                .arg(birth)
                                                .arg(region.isEmpty() ? QStringLiteral("未设置") : region)
                                                .arg(sign));
    }
}

void MainWindow::showGroupProfileCard(const QString &conversationId)
{
    selectedGroupConversationId_ = conversationId;
    sendGroupProfileGetReq(conversationId);
    const model::ConversationItem conv = conversationsById_.value(conversationId);
    const QString title = conv.title.isEmpty() ? conversationId : conv.title;
    const int memberCount = conv.memberCount > 0 ? conv.memberCount : -1;
    const QString desc = conv.description.trimmed().isEmpty() ? QStringLiteral("暂无描述") : conv.description.trimmed();
    if (groupProfileTitleLabel_ != nullptr) {
        groupProfileTitleLabel_->setText(title);
    }
    if (groupProfileMetaLabel_ != nullptr) {
        groupProfileMetaLabel_->setText(QStringLiteral("会话ID: %1 | 成员数: %2")
                                            .arg(conversationId)
                                            .arg(memberCount > 0 ? QString::number(memberCount) : QStringLiteral("-")));
    }
    if (groupProfileDetailLabel_ != nullptr) {
        groupProfileDetailLabel_->setText(QStringLiteral("群描述: %1\n群主ID: %2\n创建时间: %3")
                                              .arg(desc)
                                              .arg(conv.ownerUserId.isEmpty() ? QStringLiteral("未知") : conv.ownerUserId)
                                              .arg(formatMessageTime(conv.createdAt)));
    }
}

void MainWindow::applyConversationSearch(const QString &keyword)
{
    conversationSearchKeyword_ = keyword;
    if (statusStack_ != nullptr && statusStack_->currentWidget() == contactsListWidget_) {
        refreshContactsList();
    } else {
        refreshConversationList();
    }
}

void MainWindow::openCreateGroupDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("创建群聊"));
    dlg.resize(700, 460);

    auto *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *groupNameEdit = new QLineEdit(&dlg);
    groupNameEdit->setPlaceholderText(QStringLiteral("请输入群名称"));
    root->addWidget(groupNameEdit);

    auto *selector = new FriendSelectorWidget(&dlg);
    root->addWidget(selector, 1);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttonBox->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    buttonBox->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    root->addWidget(buttonBox);

    QSet<QString> selectedAccounts;
    if (!selfAccount_.isEmpty()) {
        selectedAccounts.insert(selfAccount_);
    }

    selector->setFriends(friendsByAccount_.values(), selfAccount_);
    selector->setSelectedAccounts(selectedAccounts);
    QObject::connect(buttonBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttonBox, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString groupName = groupNameEdit->text().trimmed();
        if (groupName.isEmpty()) {
            QMessageBox::warning(&dlg, QStringLiteral("提示"), QStringLiteral("请输入群名称。"));
            return;
        }

        const QStringList out = selector->selectedAccountsWithoutSelf();
        if (out.isEmpty()) {
            QMessageBox::warning(&dlg, QStringLiteral("提示"), QStringLiteral("请至少选择一位好友。"));
            return;
        }
        sendGroupCreateReq(groupName, out);
        dlg.accept();
    });

    dlg.exec();
}

QString MainWindow::cacheFilePath() const
{
    const QString account = selfAccount_.trimmed().isEmpty() ? QStringLiteral("anonymous") : selfAccount_.trimmed();
    const QString dirPath = QCoreApplication::applicationDirPath() + QStringLiteral("/cache");
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    return dirPath + QStringLiteral("/") + account + QStringLiteral("_main_cache.json");
}

void MainWindow::saveLocalCache() const
{
    if (selfAccount_.trimmed().isEmpty()) {
        return;
    }

    QJsonObject root;
    root.insert(QStringLiteral("account"), selfAccount_);
    QJsonObject self;
    self.insert(QStringLiteral("account"), selfAccount_);
    self.insert(QStringLiteral("nickname"), selfNickname_);
    self.insert(QStringLiteral("signature"), selfSignature_);
    self.insert(QStringLiteral("avatar"), selfAvatar_);
    self.insert(QStringLiteral("avatar_url"), selfProfile_.avatarUrl);
    self.insert(QStringLiteral("avatar_local_path"), selfAvatarLocalPath_);
    self.insert(QStringLiteral("gender"), selfProfile_.gender);
    self.insert(QStringLiteral("birthday"), selfProfile_.birthday);
    self.insert(QStringLiteral("country"), selfProfile_.country);
    self.insert(QStringLiteral("province"), selfProfile_.province);
    self.insert(QStringLiteral("city"), selfProfile_.city);
    root.insert(QStringLiteral("self"), self);

    QJsonArray friends;
    for (auto it = friendsByAccount_.cbegin(); it != friendsByAccount_.cend(); ++it) {
        const model::FriendItem &f = it.value();
        QJsonObject obj;
        obj.insert(QStringLiteral("account"), f.account);
        obj.insert(QStringLiteral("nickname"), f.nickname);
        obj.insert(QStringLiteral("avatar"), f.avatar);
        obj.insert(QStringLiteral("signature"), f.signature);
        obj.insert(QStringLiteral("gender"), f.gender);
        obj.insert(QStringLiteral("birthday"), f.birthday);
        obj.insert(QStringLiteral("country"), f.country);
        obj.insert(QStringLiteral("province"), f.province);
        obj.insert(QStringLiteral("city"), f.city);
        friends.append(obj);
    }
    root.insert(QStringLiteral("friends"), friends);

    QJsonArray conversations;
    for (auto it = conversationsById_.cbegin(); it != conversationsById_.cend(); ++it) {
        const model::ConversationItem &c = it.value();
        QJsonObject obj;
        obj.insert(QStringLiteral("conversation_id"), c.conversationId);
        obj.insert(QStringLiteral("type"), model::conversationTypeToString(c.type));
        obj.insert(QStringLiteral("title"), c.title);
        obj.insert(QStringLiteral("avatar"), c.avatar);
        obj.insert(QStringLiteral("peer_account"), c.peerAccount);
        obj.insert(QStringLiteral("last_sender"), c.lastSender);
        obj.insert(QStringLiteral("last_content"), c.lastContent);
        obj.insert(QStringLiteral("preview_text"), c.previewText);
        obj.insert(QStringLiteral("member_count"), c.memberCount);
        obj.insert(QStringLiteral("description"), c.description);
        obj.insert(QStringLiteral("owner_user_id"), c.ownerUserId);
        obj.insert(QStringLiteral("created_at"), c.createdAt);
        obj.insert(QStringLiteral("ts"), c.ts);
        obj.insert(QStringLiteral("unread"), c.unread);
        conversations.append(obj);
    }
    root.insert(QStringLiteral("conversations"), conversations);

    QJsonObject historyObj;
    for (auto it = historyCacheByConversationId_.cbegin(); it != historyCacheByConversationId_.cend(); ++it) {
        QJsonArray arr;
        const QVector<model::MessageItem> messages = it.value();
        const int keep = qMin(80, messages.size());
        for (int i = messages.size() - keep; i < messages.size(); ++i) {
            if (i >= 0) {
                arr.append(model::messageToJson(messages.at(i)));
            }
        }
        historyObj.insert(it.key(), arr);
    }
    root.insert(QStringLiteral("history"), historyObj);

    QFile f(cacheFilePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    f.close();
}

void MainWindow::loadLocalCache()
{
    QFile f(cacheFilePath());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return;
    }

    const QJsonObject root = doc.object();
    const QJsonObject self = root.value(QStringLiteral("self")).toObject();
    if (!self.isEmpty()) {
        selfAccount_ = self.value(QStringLiteral("account")).toString(selfAccount_);
        selfNickname_ = self.value(QStringLiteral("nickname")).toString(selfNickname_);
        selfSignature_ = self.value(QStringLiteral("signature")).toString(selfSignature_);
        selfAvatar_ = self.value(QStringLiteral("avatar_url")).toString(self.value(QStringLiteral("avatar")).toString(selfAvatar_));
        selfAvatarLocalPath_ = self.value(QStringLiteral("avatar_local_path")).toString(selfAvatarLocalPath_);
        selfProfile_.account = selfAccount_;
        selfProfile_.nickname = selfNickname_;
        selfProfile_.signature = selfSignature_;
        selfProfile_.avatarUrl = selfAvatar_;
        selfProfile_.gender = self.value(QStringLiteral("gender")).toString(selfProfile_.gender);
        selfProfile_.birthday = self.value(QStringLiteral("birthday")).toString(selfProfile_.birthday);
        selfProfile_.country = self.value(QStringLiteral("country")).toString(selfProfile_.country);
        selfProfile_.province = self.value(QStringLiteral("province")).toString(selfProfile_.province);
        selfProfile_.city = self.value(QStringLiteral("city")).toString(selfProfile_.city);
        applySelfProfileToTopBar();
    }

    const QJsonArray friends = root.value(QStringLiteral("friends")).toArray();
    const QJsonArray conversations = root.value(QStringLiteral("conversations")).toArray();

    friendsByAccount_.clear();
    for (const QJsonValue &v : friends) {
        if (!v.isObject()) {
            continue;
        }
        const model::FriendItem item = model::friendFromServer(v.toObject());
        if (!item.account.isEmpty()) {
            friendsByAccount_.insert(item.account, item);
        }
    }

    conversationsById_.clear();
    for (const QJsonValue &v : conversations) {
        if (!v.isObject()) {
            continue;
        }
        const model::ConversationItem item = model::conversationFromServer(v.toObject());
        if (!item.conversationId.isEmpty()) {
            conversationsById_.insert(item.conversationId, item);
        }
    }

    historyCacheByConversationId_.clear();
    const QJsonObject history = root.value(QStringLiteral("history")).toObject();
    for (auto it = history.begin(); it != history.end(); ++it) {
        if (!it.value().isArray()) {
            continue;
        }
        QVector<model::MessageItem> msgs;
        const QJsonArray arr = it.value().toArray();
        msgs.reserve(arr.size());
        for (const QJsonValue &msgVal : arr) {
            if (!msgVal.isObject()) {
                continue;
            }
            msgs.push_back(model::messageFromServer(msgVal.toObject()));
        }
        historyCacheByConversationId_.insert(it.key(), msgs);
    }
}

// ==================== [修改] 无边框拖拽/边缘缩放实现 ====================

int MainWindow::hitTestResizeEdges(const QPoint &pos) const
{
    if (isMaximized()) {
        return EdgeNone;
    }

    int edges = EdgeNone;
    const QRect r = rect();

    if (pos.x() >= 0 && pos.x() <= resizeBorderWidth_) {
        edges |= EdgeLeft;
    } else if (pos.x() <= r.width() && pos.x() >= r.width() - resizeBorderWidth_) {
        edges |= EdgeRight;
    }

    if (pos.y() >= 0 && pos.y() <= resizeBorderWidth_) {
        edges |= EdgeTop;
    } else if (pos.y() <= r.height() && pos.y() >= r.height() - resizeBorderWidth_) {
        edges |= EdgeBottom;
    }

    return edges;
}

bool MainWindow::isInDraggableTopBar(const QPoint &pos) const
{
    if (topBar_ == nullptr || isMaximized()) {
        return false;
    }

    const QPoint localToTopBar = topBar_->mapFrom(this, pos);
    if (!QRect(QPoint(0, 0), topBar_->size()).contains(localToTopBar)) {
        return false;
    }

    QWidget *child = childAt(pos);
    if (qobject_cast<QPushButton *>(child) != nullptr) {
        return false;
    }

    return true;
}

void MainWindow::updateCursorShape(int edges)
{
    if (edges == (EdgeLeft | EdgeTop) || edges == (EdgeRight | EdgeBottom)) {
        setCursor(Qt::SizeFDiagCursor);
    } else if (edges == (EdgeRight | EdgeTop) || edges == (EdgeLeft | EdgeBottom)) {
        setCursor(Qt::SizeBDiagCursor);
    } else if (edges & (EdgeLeft | EdgeRight)) {
        setCursor(Qt::SizeHorCursor);
    } else if (edges & (EdgeTop | EdgeBottom)) {
        setCursor(Qt::SizeVerCursor);
    } else {
        unsetCursor();
    }
}

QRect MainWindow::calcResizedGeometry(const QPoint &globalPos) const
{
    QRect g = dragStartGeometry_;
    const QPoint delta = globalPos - dragStartGlobalPos_;

    if (activeResizeEdges_ & EdgeLeft) {
        g.setLeft(g.left() + delta.x());
    }
    if (activeResizeEdges_ & EdgeRight) {
        g.setRight(g.right() + delta.x());
    }
    if (activeResizeEdges_ & EdgeTop) {
        g.setTop(g.top() + delta.y());
    }
    if (activeResizeEdges_ & EdgeBottom) {
        g.setBottom(g.bottom() + delta.y());
    }

    if (g.width() < minimumWidth()) {
        if (activeResizeEdges_ & EdgeLeft) {
            g.setLeft(g.right() - minimumWidth() + 1);
        } else {
            g.setRight(g.left() + minimumWidth() - 1);
        }
    }

    if (g.height() < minimumHeight()) {
        if (activeResizeEdges_ & EdgeTop) {
            g.setTop(g.bottom() - minimumHeight() + 1);
        } else {
            g.setBottom(g.top() + minimumHeight() - 1);
        }
    }

    return g;
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int edges = hitTestResizeEdges(event->pos());
        if (edges != EdgeNone) {
            resizing_ = true;
            activeResizeEdges_ = edges;
            dragStartGlobalPos_ = event->globalPosition().toPoint();
            dragStartGeometry_ = geometry();
            event->accept();
            return;
        }

        if (isInDraggableTopBar(event->pos())) {
            dragging_ = true;
            dragStartGlobalPos_ = event->globalPosition().toPoint();
            dragStartGeometry_ = geometry();
            event->accept();
            return;
        }
    }

    QMainWindow::mousePressEvent(event);
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (resizing_) {
        setGeometry(calcResizedGeometry(event->globalPosition().toPoint()));
        event->accept();
        return;
    }

    if (dragging_) {
        const QPoint delta = event->globalPosition().toPoint() - dragStartGlobalPos_;
        move(dragStartGeometry_.topLeft() + delta);
        event->accept();
        return;
    }

    updateCursorShape(hitTestResizeEdges(event->pos()));
    QMainWindow::mouseMoveEvent(event);
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        resizing_ = false;
        activeResizeEdges_ = EdgeNone;
    }
    QMainWindow::mouseReleaseEvent(event);
}

void MainWindow::leaveEvent(QEvent *event)
{
    if (!dragging_ && !resizing_) {
        unsetCursor();
    }
    QMainWindow::leaveEvent(event);
}

void MainWindow::handleProfileEvent(const QString &eventName, const QJsonObject &root)
{
    if (eventName != QStringLiteral("profile_updated")) {
        return;
    }

    const profile::UserProfile p = profile::userProfileFromJson(root);
    const QString account = p.account.trimmed();
    if (!account.isEmpty() && account != selfAccount_) {
        model::FriendItem f = friendsByAccount_.value(account);
        if (f.account.isEmpty()) {
            f.account = account;
        }
        if (!p.nickname.isEmpty()) f.nickname = p.nickname;
        if (!p.avatarUrl.isEmpty()) f.avatar = p.avatarUrl;
        f.signature = p.signature;
        f.gender = p.gender;
        f.birthday = p.birthday;
        f.country = p.country;
        f.province = p.province;
        f.city = p.city;
        friendsByAccount_.insert(account, f);

        for (auto it = conversationsById_.begin(); it != conversationsById_.end(); ++it) {
            model::ConversationItem conv = it.value();
            if (conv.type == model::ConversationType::Direct && conv.peerAccount == account) {
                if (!p.nickname.isEmpty()) {
                    conv.title = p.nickname;
                }
                if (!p.avatarUrl.isEmpty()) {
                    conv.avatar = p.avatarUrl;
                }
                it.value() = conv;
            }
        }

        if (!p.avatarUrl.isEmpty()) {
            for (auto it = historyCacheByConversationId_.begin(); it != historyCacheByConversationId_.end(); ++it) {
                QVector<model::MessageItem> msgs = it.value();
                bool changed = false;
                for (model::MessageItem &m : msgs) {
                    if (!m.senderAccount.isEmpty() && m.senderAccount == account) {
                        m.senderAvatar = p.avatarUrl;
                        changed = true;
                    }
                }
                if (changed) {
                    it.value() = msgs;
                }
            }
        }

        refreshContactsList();
        refreshConversationList();
        if (!selectedContactAccount_.isEmpty() && selectedContactAccount_ == account) {
            showFriendProfileCard(account);
        }
        if (!currentConversationId_.isEmpty()) {
            const model::ConversationItem current = conversationsById_.value(currentConversationId_);
            if (current.type == model::ConversationType::Direct && current.peerAccount == account) {
                renderCurrentConversation();
            }
        }
        saveLocalCache();
        return;
    }

    if (!p.nickname.isEmpty()) selfProfile_.nickname = p.nickname;
    selfProfile_.signature = p.signature;
    if (!p.avatarUrl.isEmpty()) selfProfile_.avatarUrl = p.avatarUrl;
    if (!p.gender.isEmpty()) selfProfile_.gender = p.gender;
    selfProfile_.birthday = p.birthday;
    selfProfile_.country = p.country;
    selfProfile_.province = p.province;
    selfProfile_.city = p.city;

    selfNickname_ = selfProfile_.nickname;
    selfSignature_ = selfProfile_.signature;
    selfAvatar_ = selfProfile_.avatarUrl;
    applySelfProfileToTopBar();
    saveLocalCache();
}
