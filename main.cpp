#include "mainwindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSqlQuery>
#include <QSqlError>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QPen>
#include <QBrush>
#include <algorithm>
#include <cmath>
#include "databasemanager.h"
#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    DatabaseManager::initDatabase();
    MainWindow w;
    w.show();
    return a.exec();
}
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setupUiCode();
    process = new QProcess(this);

    connect(btnLoadFile, &QPushButton::clicked, this, &MainWindow::onLoadFile);
    connect(btnLoadDb, &QPushButton::clicked, this, &MainWindow::onLoadDb);
    connect(btnRunUspex, &QPushButton::clicked, this, &MainWindow::onRunUspex);
    connect(btnShowHull, &QPushButton::clicked, this, &MainWindow::onShowHull);

    connect(process, &QProcess::readyReadStandardOutput, [this]() {
        textEdit->append(QString::fromLocal8Bit(process->readAllStandardOutput()).trimmed());
    });
    connect(process, &QProcess::readyReadStandardError, [this]() {
        textEdit->append("ERR: " + QString::fromLocal8Bit(process->readAllStandardError()).trimmed());
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            [this](int code, QProcess::ExitStatus) {
                textEdit->append(QString("Процесс завершён с кодом: %1").arg(code));
            });
}

MainWindow::~MainWindow() {}

void MainWindow::setupUiCode() {
    setWindowTitle("Convex Hull — Поиск стабильных фаз (Вариант 8)");
    resize(1100, 650);

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QHBoxLayout *mainLayout = new QHBoxLayout(central);

    // Левая колонка: таблица + кнопки
    QVBoxLayout *leftLayout = new QVBoxLayout();
    tableWidget = new QTableWidget(0, 5, this);
    tableWidget->setHorizontalHeaderLabels({"ID", "Состав (x)", "Энергия", "E_hull", "Статус"});
    tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    leftLayout->addWidget(tableWidget);

    btnLoadFile = new QPushButton("Загрузить CSV / USPEX", this);
    btnLoadDb = new QPushButton("Загрузить из БД", this);
    btnRunUspex = new QPushButton("Рассчитать (Запустить USPEX)", this);
    btnShowHull = new QPushButton("Показать Hull", this);

    leftLayout->addWidget(btnLoadFile);
    leftLayout->addWidget(btnLoadDb);
    leftLayout->addWidget(btnRunUspex);
    leftLayout->addWidget(btnShowHull);

    // Правая колонка: график + лог
    QVBoxLayout *rightLayout = new QVBoxLayout();
    scene = new QGraphicsScene(this);
    graphicsView = new QGraphicsView(scene, this);
    graphicsView->setRenderHint(QPainter::Antialiasing);
    rightLayout->addWidget(graphicsView, 3);

    textEdit = new QTextEdit(this);
    textEdit->setReadOnly(true);
    textEdit->setPlaceholderText("Лог работы USPEX / расчётов...");
    rightLayout->addWidget(textEdit, 1);

    mainLayout->addLayout(leftLayout, 2);
    mainLayout->addLayout(rightLayout, 3);
}

void MainWindow::updateTable(const std::vector<PhasePoint>& points) {
    tableWidget->setRowCount(static_cast<int>(points.size()));
    for (int i = 0; i < static_cast<int>(points.size()); ++i) {
        const auto& p = points[i];
        tableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(p.id)));
        tableWidget->setItem(i, 1, new QTableWidgetItem(QString::number(p.composition, 'f', 3)));
        tableWidget->setItem(i, 2, new QTableWidgetItem(QString::number(p.energy, 'f', 4)));
        tableWidget->setItem(i, 3, new QTableWidgetItem(QString::number(p.e_hull, 'f', 4)));
        tableWidget->setItem(i, 4, new QTableWidgetItem(p.is_stable ? "Стабильна" : "Нестабильна"));
    }
}

void MainWindow::saveResultsToDb(const std::vector<PhasePoint>& points) {
    QSqlQuery query;
    query.exec("DELETE FROM Results");
    query.prepare("INSERT INTO Results (composition, e_hull, is_stable) VALUES (?, ?, ?)");
    for (const auto& p : points) {
        query.addBindValue(p.composition);
        query.addBindValue(p.e_hull);
        query.addBindValue(p.is_stable ? 1 : 0);
        query.exec();
    }
}

void MainWindow::onLoadFile() {
    QString filePath = QFileDialog::getOpenFileName(this, "Выберите файл с кандидатами", "", "CSV/Text (*.csv *.txt);;Все файлы (*)");
    if (filePath.isEmpty()) return;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        textEdit->append("Не удалось открыть файл: " + filePath);
        return;
    }

    QSqlQuery clearQuery("DELETE FROM Candidates");
    QSqlQuery insQuery;
    insQuery.prepare("INSERT INTO Candidates (composition, energy) VALUES (?, ?)");

    QTextStream in(&file);
    int count = 0;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith("#") || line.contains("composition")) continue;

        // Поддержка разделителей: запятая, точка с запятой или пробел
        QStringList parts = line.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            bool ok1 = false, ok2 = false;
            double comp = parts[0].toDouble(&ok1);
            double en = parts[1].toDouble(&ok2);
            if (ok1 && ok2) {
                insQuery.addBindValue(comp);
                insQuery.addBindValue(en);
                insQuery.exec();
                count++;
            }
        }
    }
    file.close();
    textEdit->append(QString("Импортировано из файла в БД: %1 точек.").arg(count));
    onLoadDb(); // Сразу подгружаем из БД в таблицу
}

void MainWindow::onLoadDb() {
    currentPoints.clear();
    QSqlQuery query("SELECT id, composition, energy FROM Candidates");

    if (!query.next()) {
        textEdit->append("БД пуста. Загружаю демо-данные в Candidates...");
        QSqlQuery ins;
        ins.exec("INSERT INTO Candidates (composition, energy) VALUES "
                 "(0.0, 0.0), (0.2, -0.45), (0.25, -0.2), (0.5, -0.8), "
                 "(0.5, -0.55), (0.75, -0.5), (0.8, -0.15), (1.0, 0.0)");
        query.exec("SELECT id, composition, energy FROM Candidates");
    } else {
        query.previous();
    }

    while (query.next()) {
        PhasePoint p;
        p.id = query.value(0).toInt();
        p.composition = query.value(1).toDouble();
        p.energy = query.value(2).toDouble();
        p.e_hull = 0.0;
        // ВРЕМЕННАЯ ЗАГЛУШКА: напарник заменит это на вызов ConvexHullBuilder::compute(currentPoints)
        p.is_stable = (p.energy <= -0.4 || p.composition == 0.0 || p.composition == 1.0);
        currentPoints.push_back(p);
    }

    saveResultsToDb(currentPoints);
    updateTable(currentPoints);
    textEdit->append(QString("Загружено фаз из БД: %1 (результаты сохранены в Results).").arg(currentPoints.size()));
}

void MainWindow::onRunUspex() {
    textEdit->append("Запуск внешнего расчёта (USPEX / скрипт генерации)...");
    // Если напарник положит generate_data.py рядом с .exe, можно запускать его так:
    // process->start("python", {"generate_data.py"});
    process->start("cmd.exe", {"/c", "echo USPEX: Calculation started... && echo USPEX: Done!"});
}

void MainWindow::onShowHull() {
    if (currentPoints.empty()) {
        textEdit->append("Сначала загрузите данные из БД!");
        return;
    }

    scene->clear();

    double w = 650.0;
    double h = 400.0;
    double pad = 40.0;

    double minE = 0.0, maxE = 0.0;
    for (const auto& p : currentPoints) {
        minE = std::min(minE, p.energy);
        maxE = std::max(maxE, p.energy);
    }
    if (std::abs(maxE - minE) < 1e-6) maxE = minE + 1.0;

    auto mapX = [&](double comp) { return pad + comp * (w - 2 * pad); };
    auto mapY = [&](double en) {
        return pad + (1.0 - (en - minE) / (maxE - minE)) * (h - 2 * pad);
    };

    // Оси координат
    scene->addLine(pad, h - pad, w - pad, h - pad, QPen(Qt::gray, 1));
    scene->addLine(pad, pad, pad, h - pad, QPen(Qt::gray, 1));

    // Собираем стабильные точки для линии оболочки
    std::vector<PhasePoint> hullPoints;
    for (const auto& p : currentPoints) {
        if (p.is_stable) hullPoints.push_back(p);
    }
    std::sort(hullPoints.begin(), hullPoints.end(), [](const PhasePoint& a, const PhasePoint& b) {
        return a.composition < b.composition;
    });

    // Зелёная линия выпуклой оболочки
    QPen hullPen(Qt::darkGreen, 2);
    for (size_t i = 1; i < hullPoints.size(); ++i) {
        scene->addLine(mapX(hullPoints[i - 1].composition), mapY(hullPoints[i - 1].energy),
                       mapX(hullPoints[i].composition), mapY(hullPoints[i].energy), hullPen);
    }

    // Точки (зелёные = на оболочке, жёлтые = метастабильные E_hull < 0.05, красные = нестабильные)
    for (const auto& p : currentPoints) {
        double px = mapX(p.composition);
        double py = mapY(p.energy);
        double r = p.is_stable ? 5.0 : 3.5;
        QColor color = Qt::red;
        if (p.is_stable) color = Qt::green;
        else if (p.e_hull > 0.0 && p.e_hull < 0.05) color = Qt::yellow;

        scene->addEllipse(px - r, py - r, r * 2, r * 2, QPen(Qt::black, 0.5), QBrush(color));
    }

    graphicsView->fitInView(scene->itemsBoundingRect(), Qt::KeepAspectRatio);
    textEdit->append("График Convex Hull построен.");
}