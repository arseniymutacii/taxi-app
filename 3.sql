QT += core gui sql
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets
TARGET = FurnitureApp
TEMPLATE = app
SOURCES += main.cpp \
           mainwindow.cpp
HEADERS += mainwindow.h
FORMS += mainwindow.ui


#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardItemModel>
#include <QMessageBox>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_btnFilter_clicked();
    void on_btnShowAll_clicked();
    void on_btnFind_clicked();
    void on_comboSortField_currentIndexChanged(int index);
    void on_radioAsc_toggled(bool checked);
    void on_radioDesc_toggled(bool checked);

private:
    Ui::MainWindow *ui;
    QStandardItemModel *model;
    void setupDatabase();
    void loadData();
    void updateFooter();
    QString getSortField();
    QString getSortOrder();
};
#endif // MAINWINDOW_H


#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QSqlError>
#include <QColor>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow) {
    ui->setupUi(this);
    model = new QStandardItemModel(this);
    ui->tableView->setModel(model);
    
    setupDatabase();
    loadData();
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::setupDatabase() {
    QSqlDatabase db = QSqlDatabase::addDatabase("QMYSQL");
    db.setHostName("localhost");
    db.setDatabaseName("FurnitureFactory");
    db.setUserName("sa"); // или root
    db.setPassword("De_05"); // ваш пароль
    
    if (!db.open()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось подключиться к БД: " + db.lastError().text());
    }
    
    // Заполнение ComboBox заказчиками
    QSqlQuery query("SELECT name FROM Customers WHERE is_buyer = TRUE");
    ui->comboCustomer->addItem("Все");
    while (query.next()) {
        ui->comboCustomer->addItem(query.value(0).toString());
    }
}

void MainWindow::loadData() {
    model->clear();
    model->setHorizontalHeaderLabels({"Заказчик", "Город", "Телефон", "Дата заказа", "Сумма заказа"});
    
    QString sql = "SELECT c.name, c.address, c.phone, o.order_date, o.total_amount "
                  "FROM Orders o JOIN Customers c ON o.customer_id = c.id WHERE 1=1";
    
    // Фильтрация по клиенту
    if (ui->comboCustomer->currentText() != "Все") {
        sql += " AND c.name = '" + ui->comboCustomer->currentText() + "'";
    }
    
    // Сортировка
    sql += " ORDER BY " + getSortField() + " " + getSortOrder();
    
    QSqlQuery query(sql);
    int row = 0;
    double totalSum = 0;
    int totalCount = 0;
    
    while (query.next()) {
        model->setItem(row, 0, new QStandardItem(query.value(0).toString()));
        model->setItem(row, 1, new QStandardItem(query.value(1).toString()));
        model->setItem(row, 2, new QStandardItem(query.value(2).toString()));
        model->setItem(row, 3, new QStandardItem(query.value(3).toDate().toString("dd.MM.yyyy")));
        
        double sum = query.value(4).toDouble();
        model->setItem(row, 4, new QStandardItem(QString::number(sum, 'f', 2)));
        
        totalSum += sum;
        totalCount++;
        row++;
    }
    
    updateFooter(totalCount, totalSum);
}

void MainWindow::updateFooter(int count = 0, double sum = 0.0) {
    ui->lblTotalOrders->setText("Всего заказов: " + QString::number(count));
    ui->lblTotalSum->setText("Общая сумма: " + QString::number(sum, 'f', 2) + " руб.");
}

QString MainWindow::getSortField() {
    int idx = ui->comboSortField->currentIndex();
    if (idx == 0) return "c.name";
    if (idx == 1) return "o.order_date";
    return "o.total_amount";
}

QString MainWindow::getSortOrder() {
    return ui->radioAsc->isChecked() ? "ASC" : "DESC";
}

void MainWindow::on_btnFilter_clicked() { loadData(); }
void MainWindow::on_btnShowAll_clicked() { 
    ui->comboCustomer->setCurrentIndex(0); 
    loadData(); 
}
void MainWindow::on_comboSortField_currentIndexChanged(int) { loadData(); }
void MainWindow::on_radioAsc_toggled(bool) { loadData(); }
void MainWindow::on_radioDesc_toggled(bool) { loadData(); }

void MainWindow::on_btnFind_clicked() {
    QString searchText = ui->lineEditSearch->text().toLower();
    if (searchText.isEmpty()) return;
    
    // Сброс цвета перед новым поиском
    for (int r = 0; r < model->rowCount(); ++r) {
        for (int c = 0; c < model->columnCount(); ++c) {
            model->item(r, c)->setBackground(Qt::white);
        }
    }
    
    // Подсветка совпадений
    for (int r = 0; r < model->rowCount(); ++r) {
        for (int c = 0; c < model->columnCount(); ++c) {
            if (model->item(r, c)->text().toLower().contains(searchText)) {
                model->item(r, c)->setBackground(Qt::yellow);
            }
        }
    }
}
