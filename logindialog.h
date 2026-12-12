#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>

class QLineEdit;
class QLabel;

class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);
    int employeeId() const { return m_employeeId; }
    QString employeeName() const { return m_employeeName; }
    QString role() const { return m_role; }

private slots:
    void tryLogin();

private:
    QLineEdit *m_user;
    QLineEdit *m_pass;
    QLabel *m_error;
    int m_employeeId = -1;
    QString m_employeeName;
    QString m_role;
};

#endif