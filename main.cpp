#include "mainwindow.h"
#include "logindialog.h"
#include <QApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QMessageBox>

bool connectToDatabase()
{
    const QStringList drivers = {
        "MariaDB ODBC 3.2 Driver",
        "MariaDB ODBC 3.1 Driver",
        "MariaDB ODBC 3.3 Driver",
        "MariaDB ODBC 3.0 Driver"
    };

    QSqlDatabase db = QSqlDatabase::addDatabase("QODBC");
    QString lastError;

    for (const QString &driver : drivers) {
        db.setDatabaseName(QString(
            "DRIVER={%1};SERVER=127.0.0.1;PORT=3306;"
            "DATABASE=garage_db;UID=root;PWD=;CHARSET=utf8mb4;NO_SSPS=1").arg(driver));
        if (db.open())
            return true;
        lastError = db.lastError().text();
    }

    QMessageBox::critical(nullptr, "Database Error",
        "Could not connect to the database.\n"
        "Make sure MySQL is running in XAMPP.\n\n" + lastError);
    return false;
}

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    if (!connectToDatabase())
        return 1;

    LoginDialog login;
    if (login.exec() != QDialog::Accepted)
        return 0;

    MainWindow w(login.employeeId(), login.employeeName());
    w.show();
    return a.exec();
}
