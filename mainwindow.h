#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVector>

class QLineEdit;
class QLabel;
class QPushButton;
class QTableWidget;
class QDateEdit;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(int employeeId, const QString &employeeName, QWidget *parent = nullptr);

private slots:
    void carIn();
    void carOut();
    void refreshMap();
    void refreshRevenue();
    void spotClicked(int spotId);
    void search();
    void exportReport();

private:
    QWidget *buildEntryBox();
    QWidget *buildExitBox();
    QWidget *buildMapBox();
    QWidget *buildReportBox();
    QWidget *buildSearchBox();
    QString friendlyError(const QString &err) const;
    void resetSelectedSpot();

    int m_employeeId;
    int m_selectedSpot = 0;               // 0 = first free spot automatically

    QLineEdit *m_inPlate, *m_inType, *m_inOwner, *m_inPhone;
    QLabel *m_selectedSpotLabel;
    QLineEdit *m_outPlate;
    QLabel *m_invoiceLabel;
    QLabel *m_freeLabel;
    QVector<QPushButton *> m_spotButtons; // index = spot_id - 1
    QLabel *m_revenueLabel;
    QDateEdit *m_reportDate;
    QLineEdit *m_searchEdit;
    QTableWidget *m_searchTable;
};

#endif
