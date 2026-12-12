#include "logindialog.h"
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QSqlQuery>
#include <QSqlError>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("Garage System - Login");
    setFixedWidth(340);

    auto *title = new QLabel("Cashier Login");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 18px; font-weight: bold; margin: 8px;");

    m_user = new QLineEdit;
    m_user->setPlaceholderText("Username");
    m_pass = new QLineEdit;
    m_pass->setPlaceholderText("Password");
    m_pass->setEchoMode(QLineEdit::Password);

    m_error = new QLabel;
    m_error->setStyleSheet("color: #c0392b;");
    m_error->setAlignment(Qt::AlignCenter);

    auto *loginBtn = new QPushButton("Login");
    loginBtn->setDefault(true);

    auto *form = new QFormLayout;
    form->addRow("Username:", m_user);
    form->addRow("Password:", m_pass);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addLayout(form);
    layout->addWidget(m_error);
    layout->addWidget(loginBtn);

    connect(loginBtn, &QPushButton::clicked, this, &LoginDialog::tryLogin);
}

void LoginDialog::tryLogin()
{
    const QString user = m_user->text().trimmed();
    const QString pass = m_pass->text();

    if (user.isEmpty() || pass.isEmpty()) {
        m_error->setText("Please enter username and password.");
        return;
    }

    QSqlQuery q;
    q.prepare("SELECT employee_id, full_name, role FROM employees "
              "WHERE username = ? AND password_hash = SHA2(?, 256) AND is_active = 1");
    q.addBindValue(user);
    q.addBindValue(pass);

    if (!q.exec()) {
        m_error->setText("Database error: " + q.lastError().text());
        return;
    }

    if (q.next()) {
        m_employeeId = q.value(0).toInt();
        m_employeeName = q.value(1).toString();
        m_role = q.value(2).toString();
        accept();
    } else {
        m_error->setText("Wrong username or password.");
        m_pass->clear();
        m_pass->setFocus();
    }
}