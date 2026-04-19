#ifndef REGISTERWINDOW_H
#define REGISTERWINDOW_H

#include <QDialog>
#include <QTcpSocket>
#include <vector>

class QLineEdit;
class QPushButton;

class RegisterWindow : public QDialog
{
    Q_OBJECT

public:
    explicit RegisterWindow(QWidget *parent = nullptr);

private slots:
    void onRegisterClicked();
    void onConnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    void buildUi();
    void sendRegisterRequest(const QString &account, const QString &password, const QString &nickname);

private:
    QLineEdit *accountEdit_;
    QLineEdit *passwordEdit_;
    QLineEdit *nicknameEdit_;
    QPushButton *registerButton_;

    QTcpSocket *socket_;
    std::vector<char> inbuf_;

    QString pendingAccount_;
    QString pendingPassword_;
    QString pendingNickname_;
};

#endif // REGISTERWINDOW_H