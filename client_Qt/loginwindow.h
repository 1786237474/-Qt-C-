#ifndef LOGINWINDOW_H
#define LOGINWINDOW_H
#include <QAbstractSocket>
#include <QDialog>
#include <QVector>
#include "userinfo.h"
class QFrame;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QTcpSocket;

class LoginWindow : public QDialog
{
    Q_OBJECT

public:
    explicit LoginWindow(QWidget *parent = nullptr);



protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    void onLoginClicked();
    void onLoginConnected();
    void onLoginReadyRead();
    void onLoginSocketError(QAbstractSocket::SocketError socketError);

private:
    struct SavedAccount {
        QString account;
        QString password;
        bool rememberPassword;
    };
    bool dragging_ = false;
    bool loginSucceeded_ = false;
    QPoint dragOffset_;

private:
    void buildUi();
    void bindSignals();
    void updateClearButtons();
    void showAccountMenu();

    void loadAccounts();
    void saveAccounts() const;
    QString storageFilePath() const;
    QString mainCacheFilePathForAccount(const QString &account) const;
    QString resolveSavedAvatarPathForAccount(const QString &account) const;
    void updateLoginAvatarForAccount(const QString &account);
    int findAccountIndex(const QString &account) const;

    void sendLoginRequest(const QString &account, const QString &password);

signals:
    void loginSuccess(const UserInfo &account);

private:
    QFrame *card_;
    QLabel *avatarLabel_;
    QLineEdit *accountEdit_;
    QLineEdit *passwordEdit_;
    QToolButton *accountDropButton_;
    QToolButton *accountClearButton_;
    QToolButton *passwordClearButton_;

    QCheckBox *autoLoginCheck_;
    QCheckBox *rememberPasswordCheck_;

    QPushButton *loginButton_;
    QPushButton *closeButton_;
    QPushButton *settingsButton_;
    QPushButton *registerButton_;

    QVector<SavedAccount> accounts_;

    QTcpSocket *socket_;
    std::vector<char> inbuf_;
    QString pendingAccount_;
    QString pendingPassword_;
};
#endif // LOGINWINDOW_H
