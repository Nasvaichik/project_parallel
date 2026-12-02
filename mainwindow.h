#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QTextEdit>
#include <QPushButton>
#include <QProcess>
#include <vector>

struct PhasePoint {
    int id;
    double composition;
    double energy;
    double e_hull;
    bool is_stable;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onLoadFile();
    void onLoadDb();
    void onRunUspex();
    void onShowHull();

private:
    void setupUiCode();
    void updateTable(const std::vector<PhasePoint>& points);
    void saveResultsToDb(const std::vector<PhasePoint>& points);

    QTableWidget *tableWidget;
    QGraphicsView *graphicsView;
    QGraphicsScene *scene;
    QTextEdit *textEdit;
    QPushButton *btnLoadFile;
    QPushButton *btnLoadDb;
    QPushButton *btnRunUspex;
    QPushButton *btnShowHull;
    QProcess *process;

    std::vector<PhasePoint> currentPoints;
};

#endif // MAINWINDOW_H