// [增加] 头文件保护起始
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QAbstractSocket>
#include <QHash>
#include <QJsonObject>
#include <QDateTime>
#include <QMainWindow>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <vector>

#include "packet.h"
#include "chat_models.h"
#include "attachment_upload.h"
#include "profile_models.h"
#include "userinfo.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QDialog;
class QEvent;
class QColor;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QMouseEvent;
class QNetworkAccessManager;
class QResizeEvent;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTextEdit;
class QTcpSocket;
class QTimer;
class QUrl;
class QVBoxLayout;
class QWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void setCurrentUser(const UserInfo &user);

protected:
    // [修改] 无边框窗口：拖拽/缩放事件
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class NavPage {
        Message,
        Contacts,
        Settings
    };

    enum class ToolButtonKind {
        None,
        Emoji,
        Image,
        File
    };

    void buildMainPage();
    void bindSignals();
    void populateDemoData();
    void openSettingsDialog();
    void initIconButtons();
    void updateNavButtonsUi();
    void updateToolButtonsUi();
    void applySelectedButtonStyle(QPushButton *button, bool selected);

    // [增加] 网络与协议处理
    void ensureChatSocketConnected();
    void sendPacket(chat::MsgType type, const QString &payload);
    void sendSyncReq();
    void sendHistoryReq(const QString &conversationId, const QString &beforeMessageId = QString(), int limit = 30);
    void sendMarkReadReq(const QString &conversationId);
    void sendFriendAddReq(const QString &friendAccount);
    void sendGroupCreateReq(const QString &groupName, const QStringList &accounts);
    void sendGroupInviteReq(const QString &conversationId, const QStringList &accounts);
    void sendProfileGetReq();
    void sendProfileUpdateReq(const profile::UserProfile &profile);
    void sendGroupProfileGetReq(const QString &conversationId);
    void sendAvatarUploadReq(const QString &localFilePath);
    void sendChatContent(const QString &content, const QString &conversationId = QString());
    void onToolImageClicked();
    void onToolFileClicked();
    void refreshImagePreviewList();
    void enqueueAttachmentUploads(const QList<attachupload::UploadResult> &uploads, const QString &conversationId);
    void tryStartNextAttachmentUpload();
    void startReloginFlow(const QString &message);
    void handlePacket(const chat::Packet &pkt);
    void handleSyncResp(const QJsonObject &root);
    void handleHistoryResp(const QJsonObject &root);
    void handleChatEvent(const QString &eventName, const QJsonObject &root);
    void handleUnreadEvent(const QJsonObject &root);
    void handleProfileEvent(const QString &eventName, const QJsonObject &root);

    // [增加] 本地状态刷新
    void refreshConversationList();
    void refreshContactsList();
    void refreshFriendsContactList();
    void refreshGroupsContactList();
    void updateContactsModeButtons();
    void renderCurrentConversation();
    void clearMessageWidgets();
    void appendMessageWidget(QWidget *row);
    QWidget *buildUserMessageRow(const model::MessageItem &msg, bool outgoing) const;
    QWidget *buildCenteredSystemRow(const QString &text, bool timeStyle) const;
    void appendSystemEventMessage(const QString &conversationId, const QString &text, qint64 ts);
    bool shouldInsertTimeDivider(qint64 lastTs, qint64 currentTs) const;
    QString formatMessageTime(qint64 ts) const;
    bool isMessageViewNearBottom() const;
    void scrollMessageViewToBottom();
    void scrollMessageViewToBottomDeferred();
    void setCurrentConversation(const QString &conversationId);
    void updateConversationPreview(const QString &conversationId,
                                   const QString &content,
                                   const QString &sender,
                                   qint64 ts,
                                   bool increaseUnread);
    QString selectedConversationId() const;
    model::ConversationItem conversationById(const QString &conversationId) const;
    QString formatConversationTime(qint64 ts) const;
    QString buildConversationPreview(const model::ConversationItem &conv) const;
    QColor colorForKey(const QString &key) const;
    QWidget *buildConversationItemWidget(const model::ConversationItem &conv, QWidget *parent) const;
    QWidget *buildContactItemWidget(const model::FriendItem &friendItem, QWidget *parent) const;
    QWidget *buildGroupContactItemWidget(const model::ConversationItem &groupConv, QWidget *parent) const;
    void applyConversationSearch(const QString &keyword);
    void openCreateGroupDialog();
    void openProfileEditDialog();
    void beginSignatureInlineEdit();
    void commitSignatureInlineEdit();
    void cancelSignatureInlineEdit();
    void applySelfProfileToTopBar();
    QString ensureDirectConversationForFriend(const QString &friendAccount);
    void showFriendProfileCard(const QString &friendAccount);
    void showGroupProfileCard(const QString &conversationId);
    QString resolveAvatarPathForDisplay(const QString &avatarValue) const;
    QUrl avatarFetchUrl(const QString &avatarValue) const;
    QString avatarCacheFilePathForUrl(const QUrl &url) const;
    void scheduleAvatarDownload(const QString &avatarValue, const QUrl &url) const;
    QUrl attachmentFetchUrl(const QString &fileValue) const;
    QString attachmentCacheFilePathForUrl(const QUrl &url, const QString &fileNameHint) const;
    void openFileWithCache(const QString &remoteValue, const QString &localPath, const QString &fileNameHint) const;
    QString protocolCaptureFilePath() const;
    QString sanitizePayloadForCapture(const QString &payload) const;
    void appendProtocolCaptureLine(const QString &direction, chat::MsgType type, const QString &payload, int frameBytes = -1) const;
    QString resolveDisplayAvatarLocalPath() const;
    QString cacheFilePath() const;
    void saveLocalCache() const;
    void loadLocalCache();


private slots:
    // [增加] 主页面 socket 事件槽
    void onChatSocketConnected();
    void onChatSocketReadyRead();
    void onChatSocketError(QAbstractSocket::SocketError socketError);

    // [修改] 无边框窗口：命中检测与几何计算
    int hitTestResizeEdges(const QPoint &pos) const;
    bool isInDraggableTopBar(const QPoint &pos) const;
    void updateCursorShape(int edges);
    QRect calcResizedGeometry(const QPoint &globalPos) const;

private:
    // [修改] 无边框窗口：边缘位标记
    enum ResizeEdge {
        EdgeNone = 0,
        EdgeLeft = 1 << 0,
        EdgeTop = 1 << 1,
        EdgeRight = 1 << 2,
        EdgeBottom = 1 << 3
    };

    Ui::MainWindow *ui;

    QStackedWidget *rootStack_;
    QWidget *loginPage_;
    QLineEdit *loginNickEdit_;

    QWidget *mainPage_;
    QWidget *topBar_;
    QPushButton *topAvatarButton_;
    QLabel *topNickLabel_;
    QPushButton *topSignatureLabel_;
    QStackedWidget *topSignatureStack_;
    QLineEdit *topSignatureEdit_;

    QPushButton *navMessageButton_;
    QPushButton *navContactsButton_;
    QPushButton *navSettingsButton_;
    QPushButton *toolEmojiButton_;
    QPushButton *toolImageButton_;
    QPushButton *toolFileButton_;
    NavPage currentNavPage_;
    ToolButtonKind currentToolButton_;

    QStackedWidget *statusStack_;
    QListWidget *messageListWidget_;
    QListWidget *contactsListWidget_;
    QPushButton *contactsFriendsButton_;
    QPushButton *contactsGroupsButton_;

    QLabel *conversationTitleLabel_;
    QStackedWidget *chatContentStack_;
    QWidget *chatPage_;
    QWidget *contactProfilePage_;
    QWidget *groupProfilePage_;
    QLabel *contactProfileTitleLabel_;
    QLabel *contactProfileMetaLabel_;
    QLabel *contactProfileDetailLabel_;
    QPushButton *contactProfileSendButton_;
    QLabel *groupProfileTitleLabel_;
    QLabel *groupProfileMetaLabel_;
    QLabel *groupProfileDetailLabel_;
    QPushButton *groupProfileSendButton_;
    QScrollArea *messageScrollArea_;
    QWidget *messageListContainer_;
    QVBoxLayout *messageListLayout_;
    QTextEdit *inputEdit_;
    QListWidget *imagePreviewList_;
    QPushButton *sendButton_;
    QLineEdit *msgSearchEdit_;
    QMenu *msgAddMenu_;
    QString conversationSearchKeyword_;

    QDialog *settingsDialog_;

    // [增加] 主页面网络与状态
    QTcpSocket *chatSocket_;
    QTimer *heartbeatTimer_;
    std::vector<char> chatInbuf_;
    QString selfAccount_;
    QString selfPassword_;
    QString selfNickname_;
    QString selfSignature_;
    QString selfAvatar_;
    QString selfAvatarLocalPath_;
    profile::UserProfile selfProfile_;
    profile::UserProfile pendingProfileUpdate_;
    QString pendingAvatarLocalFile_;
    bool waitingAvatarUpload_;
    bool waitingAttachmentUpload_;
    QString pendingAttachmentConversationId_;
    attachupload::UploadResult pendingAttachmentUpload_;
    QList<attachupload::UploadResult> attachmentUploadQueue_;
    QList<QString> attachmentUploadConversationQueue_;
    QList<attachupload::UploadResult> pendingImageUploads_;
    bool chatAuthed_;
    qint64 lastHeartbeatAckTs_;
    QString currentConversationId_;
    QHash<QString, model::ConversationItem> conversationsById_;
    QHash<QString, profile::GroupProfile> groupProfilesByConversationId_;
    QHash<QString, QVector<model::MessageItem>> historyCacheByConversationId_;
    QHash<QString, model::FriendItem> friendsByAccount_;
    bool syncReceived_;
    QString selectedContactAccount_;
    QString selectedGroupConversationId_;
    bool showingGroupContacts_;
    bool signatureEditPendingCommit_;
    QNetworkAccessManager *avatarNetworkManager_;
    mutable QHash<QString, QString> avatarResolvedPathByKey_;
    mutable QSet<QString> avatarDownloadingKeys_;
    mutable QSet<QString> attachmentDownloadingUrls_;

    // [修改] 无边框窗口状态
    bool dragging_;
    bool resizing_;
    QPoint dragStartGlobalPos_;
    QRect dragStartGeometry_;
    int activeResizeEdges_;
    int resizeBorderWidth_;
};

#endif // MAINWINDOW_H