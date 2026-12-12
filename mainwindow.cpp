#include "mainwindow.h"

#include <QtWidgets>
#include <QSqlQuery>
#include <QSqlError>
#include <QFile>
#include <QTextStream>

MainWindow::MainWindow(int employeeId, const QString &employeeName, QWidget *parent)
    : QMainWindow(parent), m_employeeId(employeeId)
{
    setWindowTitle("Garage System - " + employeeName);
    resize(1100, 740);

    auto *central = new QWidget;
    auto *grid = new QGridLayout(central);
    grid->addWidget(buildEntryBox(), 0, 0);
    grid->addWidget(buildExitBox(), 1, 0);
    grid->addWidget(buildMapBox(), 0, 1);
    grid->addWidget(buildReportBox(), 1, 1);
    grid->addWidget(buildSearchBox(), 2, 0, 1, 2);
    grid->setColumnStretch(1, 1);
    grid->setRowStretch(2, 1);
    setCentralWidget(central);

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { refreshMap(); refreshRevenue(); });
    timer->start(5000);

    refreshMap();
    refreshRevenue();
}

// ---------------------------------------------------------------- UI boxes

QWidget *MainWindow::buildEntryBox()
{
    auto *box = new QGroupBox("Car In");
    auto *form = new QFormLayout(box);
    m_inPlate = new QLineEdit;
    m_inType = new QLineEdit;
    m_inOwner = new QLineEdit;
    m_inPhone = new QLineEdit;
    m_selectedSpotLabel = new QLabel("Auto (first free spot)");
    auto *btn = new QPushButton("Car In");
    btn->setStyleSheet("background:#27ae60; color:white; padding:6px; font-weight:bold;");

    form->addRow("Plate number:", m_inPlate);
    form->addRow("Car type:", m_inType);
    form->addRow("Owner name:", m_inOwner);
    form->addRow("Owner phone:", m_inPhone);
    form->addRow("Spot:", m_selectedSpotLabel);
    form->addRow(btn);
    connect(btn, &QPushButton::clicked, this, &MainWindow::carIn);
    return box;
}

QWidget *MainWindow::buildExitBox()
{
    auto *box = new QGroupBox("Car Out");
    auto *layout = new QVBoxLayout(box);
    auto *row = new QHBoxLayout;
    m_outPlate = new QLineEdit;
    m_outPlate->setPlaceholderText("Plate number");
    auto *btn = new QPushButton("Car Out");
    btn->setStyleSheet("background:#c0392b; color:white; padding:6px; font-weight:bold;");
    row->addWidget(m_outPlate);
    row->addWidget(btn);

    m_invoiceLabel = new QLabel("Invoice will appear here.");
    m_invoiceLabel->setStyleSheet("border:1px solid gray; padding:8px;");
    m_invoiceLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    layout->addLayout(row);
    layout->addWidget(m_invoiceLabel);
    connect(btn, &QPushButton::clicked, this, &MainWindow::carOut);
    connect(m_outPlate, &QLineEdit::returnPressed, this, &MainWindow::carOut);
    return box;
}

QWidget *MainWindow::buildMapBox()
{
    auto *box = new QGroupBox("Garage Map (click a green spot to choose it)");
    auto *layout = new QVBoxLayout(box);
    auto *grid = new QGridLayout;

    QSqlQuery q("SELECT spot_id, spot_code, row_label, position_no FROM parking_spots ORDER BY spot_id");
    while (q.next()) {
        const int id = q.value(0).toInt();
        auto *b = new QPushButton(q.value(1).toString());
        b->setMinimumSize(60, 50);
        const int row = q.value(2).toString().at(0).unicode() - 'A';
        grid->addWidget(b, row, q.value(3).toInt() - 1);
        if (m_spotButtons.size() < id)
            m_spotButtons.resize(id);
        m_spotButtons[id - 1] = b;
        connect(b, &QPushButton::clicked, this, [this, id] { spotClicked(id); });
    }

    m_freeLabel = new QLabel;
    m_freeLabel->setStyleSheet("font-size:15px; font-weight:bold;");
    layout->addLayout(grid);
    layout->addWidget(m_freeLabel);
    return box;
}

QWidget *MainWindow::buildReportBox()
{
    auto *box = new QGroupBox("Daily Report");
    auto *layout = new QVBoxLayout(box);
    m_revenueLabel = new QLabel;
    m_revenueLabel->setStyleSheet("font-size:15px; font-weight:bold;");

    auto *row = new QHBoxLayout;
    m_reportDate = new QDateEdit(QDate::currentDate());
    m_reportDate->setCalendarPopup(true);
    m_reportDate->setDisplayFormat("yyyy-MM-dd");
    auto *btn = new QPushButton("Export to Excel");
    row->addWidget(new QLabel("Day:"));
    row->addWidget(m_reportDate);
    row->addWidget(btn);

    layout->addWidget(m_revenueLabel);
    layout->addLayout(row);
    layout->addStretch();
    connect(btn, &QPushButton::clicked, this, &MainWindow::exportReport);
    return box;
}

QWidget *MainWindow::buildSearchBox()
{
    auto *box = new QGroupBox("Search (plate number or owner name)");
    auto *layout = new QVBoxLayout(box);
    auto *row = new QHBoxLayout;
    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("Type plate number or owner name...");
    auto *btn = new QPushButton("Search");
    row->addWidget(m_searchEdit);
    row->addWidget(btn);

    m_searchTable = new QTableWidget(0, 8);
    m_searchTable->setHorizontalHeaderLabels(
        {"Plate", "Car Type", "Owner", "Phone", "Spot", "Entry", "Exit", "Cost / State"});
    m_searchTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_searchTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_searchTable->setSelectionBehavior(QAbstractItemView::SelectRows);

    layout->addLayout(row);
    layout->addWidget(m_searchTable);
    connect(btn, &QPushButton::clicked, this, &MainWindow::search);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &MainWindow::search);
    return box;
}

// ---------------------------------------------------------------- helpers

QString MainWindow::friendlyError(const QString &err) const
{
    if (err.contains("CAR_ALREADY_INSIDE") || err.contains("uq_active_car"))
        return "This car is already inside the garage.";
    if (err.contains("GARAGE_FULL"))
        return "The garage is full! There are no free spots.";
    if (err.contains("SPOT_OCCUPIED") || err.contains("uq_active_spot"))
        return "This spot is already occupied. Please choose another one.";
    if (err.contains("SPOT_NOT_FOUND"))
        return "This spot does not exist.";
    if (err.contains("CAR_NOT_INSIDE"))
        return "This car is not inside the garage.";
    return err;
}

void MainWindow::resetSelectedSpot()
{
    m_selectedSpot = 0;
    m_selectedSpotLabel->setText("Auto (first free spot)");
}

// ---------------------------------------------------------------- map

void MainWindow::refreshMap()
{
    QSqlQuery q("SELECT spot_id, spot_code, status, plate_number FROM v_spot_status");
    int freeCount = 0, total = 0;

    while (q.next()) {
        const int id = q.value(0).toInt();
        if (id < 1 || id > m_spotButtons.size() || !m_spotButtons[id - 1])
            continue;
        QPushButton *b = m_spotButtons[id - 1];
        const bool isFree = q.value(2).toString() == "free";
        ++total;

        if (isFree)
            ++freeCount;
        else if (id == m_selectedSpot)
            resetSelectedSpot();

        const QString color = isFree ? "#2ecc71" : "#e74c3c";
        const QString border = (id == m_selectedSpot) ? "3px solid #2980b9" : "1px solid #555";
        b->setStyleSheet(QString("background:%1; color:white; font-weight:bold;"
                                 "border:%2; border-radius:4px;").arg(color, border));
        b->setToolTip(isFree ? "Free" : "Plate: " + q.value(3).toString());
    }

    if (freeCount == 0 && total > 0) {
        m_freeLabel->setStyleSheet("font-size:15px; font-weight:bold; color:#c0392b;");
        m_freeLabel->setText("GARAGE FULL - no free spots!");
    } else {
        m_freeLabel->setStyleSheet("font-size:15px; font-weight:bold;");
        m_freeLabel->setText(QString("Free: %1  |  Occupied: %2").arg(freeCount).arg(total - freeCount));
    }
}

void MainWindow::spotClicked(int spotId)
{
    QSqlQuery q;
    q.prepare("SELECT spot_code, status, plate_number, owner_name, entry_time "
              "FROM v_spot_status WHERE spot_id = ?");
    q.addBindValue(spotId);
    if (!q.exec() || !q.next())
        return;

    const QString code = q.value(0).toString();
    const bool isFree = q.value(1).toString() == "free";
    const QString plate = q.value(2).toString();
    const QString owner = q.value(3).toString();
    const QString entry = q.value(4).toDateTime().toString("yyyy-MM-dd hh:mm");
    q.finish();

    if (isFree) {
        if (m_selectedSpot == spotId) {
            resetSelectedSpot();
        } else {
            m_selectedSpot = spotId;
            m_selectedSpotLabel->setText(code);
        }
        refreshMap();
    } else {
        QMessageBox::information(this, "Spot " + code,
            QString("Plate: %1\nOwner: %2\nEntered: %3").arg(plate, owner, entry));
        m_outPlate->setText(plate);
    }
}

// ---------------------------------------------------------------- car in / out

void MainWindow::carIn()
{
    const QString plate = m_inPlate->text().trimmed();
    const QString type = m_inType->text().trimmed();
    const QString owner = m_inOwner->text().trimmed();
    const QString phone = m_inPhone->text().trimmed();

    if (plate.isEmpty() || type.isEmpty() || owner.isEmpty() || phone.isEmpty()) {
        QMessageBox::warning(this, "Missing data", "Please fill in all the car fields.");
        return;
    }

    const QString spotArg = m_selectedSpot > 0 ? QString::number(m_selectedSpot) : "NULL";
    QSqlQuery q;
    q.prepare(QString("CALL sp_car_entry(?, ?, ?, ?, %1, %2)").arg(m_employeeId).arg(spotArg));
    q.addBindValue(plate);
    q.addBindValue(type);
    q.addBindValue(owner);
    q.addBindValue(phone);

    if (!q.exec()) {
        QMessageBox::warning(this, "Cannot add car", friendlyError(q.lastError().text()));
        return;
    }

    QString spotCode = "?", entry;
    if (q.next()) {
        spotCode = q.value(1).toString();
        entry = q.value(2).toDateTime().toString("yyyy-MM-dd hh:mm");
    }
    q.finish();

    QMessageBox::information(this, "Car In",
        QString("Car %1 parked at spot %2\nEntry time: %3").arg(plate, spotCode, entry));

    m_inPlate->clear();
    m_inType->clear();
    m_inOwner->clear();
    m_inPhone->clear();
    resetSelectedSpot();
    refreshMap();
}

void MainWindow::carOut()
{
    const QString plate = m_outPlate->text().trimmed();
    if (plate.isEmpty()) {
        QMessageBox::warning(this, "Missing data", "Please enter the plate number.");
        return;
    }

    QSqlQuery q;
    q.prepare("CALL sp_car_exit(?)");
    q.addBindValue(plate);
    if (!q.exec()) {
        QMessageBox::warning(this, "Cannot check out", friendlyError(q.lastError().text()));
        return;
    }

    if (q.next()) {
        const QDateTime in = q.value(4).toDateTime();
        const QDateTime out = q.value(5).toDateTime();
        const qint64 mins = in.secsTo(out) / 60;
        m_invoiceLabel->setText(QString(
            "<b>INVOICE #%1</b><br>Plate: %2<br>Owner: %3<br>Spot: %4<br>"
            "Entry: %5<br>Exit: %6<br>Duration: %7 h %8 min<br>Rate: %9 EGP/hour<br>"
            "<span style='font-size:18px;'><b>Total: %10 EGP</b></span>")
            .arg(q.value(0).toString(),
                 q.value(1).toString().toHtmlEscaped(),
                 q.value(2).toString().toHtmlEscaped(),
                 q.value(3).toString(),
                 in.toString("yyyy-MM-dd hh:mm"),
                 out.toString("yyyy-MM-dd hh:mm"),
                 QString::number(mins / 60),
                 QString::number(mins % 60),
                 QString::number(q.value(6).toDouble(), 'f', 2),
                 QString::number(q.value(7).toDouble(), 'f', 2)));
    }
    q.finish();

    m_outPlate->clear();
    refreshMap();
    refreshRevenue();
}

// ---------------------------------------------------------------- revenue / report

void MainWindow::refreshRevenue()
{
    QSqlQuery q("SELECT COUNT(*), COALESCE(SUM(total_cost), 0) FROM invoices "
                "WHERE exit_time >= CURDATE() AND exit_time < CURDATE() + INTERVAL 1 DAY");
    if (q.next())
        m_revenueLabel->setText(QString("Today: %1 cars left  |  Revenue: %2 EGP")
                                    .arg(q.value(0).toInt())
                                    .arg(q.value(1).toDouble(), 0, 'f', 2));
}

void MainWindow::exportReport()
{
    const QString day = m_reportDate->date().toString("yyyy-MM-dd");
    const QString path = QFileDialog::getSaveFileName(
        this, "Save report", QDir::homePath() + "/garage_report_" + day + ".csv",
        "Excel CSV (*.csv)");
    if (path.isEmpty())
        return;

    QSqlQuery q;
    q.prepare("SELECT i.invoice_id, c.plate_number, c.car_type, c.owner_name, s.spot_code, "
              "e.full_name, i.entry_time, i.exit_time, i.total_cost "
              "FROM invoices i "
              "JOIN cars c ON c.car_id = i.car_id "
              "JOIN parking_spots s ON s.spot_id = i.spot_id "
              "JOIN employees e ON e.employee_id = i.employee_id "
              "WHERE DATE(i.entry_time) = ? OR DATE(i.exit_time) = ? "
              "ORDER BY i.entry_time");
    q.addBindValue(day);
    q.addBindValue(day);
    if (!q.exec()) {
        QMessageBox::warning(this, "Report", q.lastError().text());
        return;
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Report", "Could not write the file. Is it open in Excel?");
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);   // so Excel reads Arabic correctly

    auto csv = [](QString s) { s.replace('"', "\"\""); return QString("\"") + s + "\""; };

    out << "Invoice,Plate,Car Type,Owner,Spot,Cashier,Entry,Exit,Cost\n";
    double total = 0;
    int cars = 0;
    while (q.next()) {
        const QDateTime exitTime = q.value(7).toDateTime();
        const bool inside = q.value(7).isNull();
        const double cost = q.value(8).toDouble();
        if (!inside && exitTime.date().toString("yyyy-MM-dd") == day) {
            total += cost;
            ++cars;
        }
        out << q.value(0).toString() << ','
            << csv(q.value(1).toString()) << ','
            << csv(q.value(2).toString()) << ','
            << csv(q.value(3).toString()) << ','
            << q.value(4).toString() << ','
            << csv(q.value(5).toString()) << ','
            << q.value(6).toDateTime().toString("yyyy-MM-dd hh:mm") << ','
            << (inside ? QString("Still inside") : exitTime.toString("yyyy-MM-dd hh:mm")) << ','
            << (inside ? QString() : QString::number(cost, 'f', 2)) << "\n";
    }
    out << "\n,,,,,,,Total revenue," << QString::number(total, 'f', 2) << "\n";
    f.close();

    QMessageBox::information(this, "Report saved",
        QString("Saved: %1\nCars that left on %2: %3\nRevenue: %4 EGP")
            .arg(path, day).arg(cars).arg(total, 0, 'f', 2));
}

// ---------------------------------------------------------------- search

void MainWindow::search()
{
    const QString text = m_searchEdit->text().trimmed();
    m_searchTable->setRowCount(0);
    if (text.isEmpty())
        return;

    QSqlQuery q;
    q.prepare("SELECT c.plate_number, c.car_type, c.owner_name, c.owner_phone, "
              "s.spot_code, i.entry_time, i.exit_time, i.total_cost "
              "FROM cars c "
              "LEFT JOIN invoices i ON i.car_id = c.car_id "
              "LEFT JOIN parking_spots s ON s.spot_id = i.spot_id "
              "WHERE c.plate_number LIKE ? OR c.owner_name LIKE ? "
              "ORDER BY i.entry_time DESC");
    const QString like = "%" + text + "%";
    q.addBindValue(like);
    q.addBindValue(like);
    if (!q.exec()) {
        QMessageBox::warning(this, "Search", q.lastError().text());
        return;
    }

    auto fmt = [](const QVariant &v) {
        return v.isNull() ? QString("-") : v.toDateTime().toString("yyyy-MM-dd hh:mm");
    };

    while (q.next()) {
        QString state;
        if (q.value(5).isNull())
            state = "No visits";
        else if (q.value(6).isNull())
            state = "INSIDE NOW";
        else
            state = QString::number(q.value(7).toDouble(), 'f', 2) + " EGP";

        const QStringList vals = {
            q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
            q.value(3).toString(), q.value(4).isNull() ? "-" : q.value(4).toString(),
            fmt(q.value(5)), fmt(q.value(6)), state};

        const int r = m_searchTable->rowCount();
        m_searchTable->insertRow(r);
        for (int c = 0; c < vals.size(); ++c)
            m_searchTable->setItem(r, c, new QTableWidgetItem(vals[c]));
    }

    if (m_searchTable->rowCount() == 0)
        QMessageBox::information(this, "Search", "No results found.");
}
