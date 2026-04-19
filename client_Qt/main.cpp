#include "mainwindow.h"
#include "loginwindow.h"
#include <QApplication>
#include <QFile>
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QFile file("://style.qss");
    if (file.open(QFile::ReadOnly)) {
        qApp->setStyleSheet(file.readAll());
    }
    MainWindow w;
    LoginWindow login;
    QObject::connect(&login, &LoginWindow::loginSuccess, &w, &MainWindow::setCurrentUser);

    if (login.exec() != QDialog::Accepted) {
        return 0;
    }
    w.show();
    return QCoreApplication::exec();
}
