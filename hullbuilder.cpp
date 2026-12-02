#include "hullbuilder.h"
#include <algorithm>
#include <cmath>
#include <omp.h> // Подключаем OpenMP для параллелизма
#include <QDebug>
#include <QElapsedTimer>

HullBuilder::HullBuilder() {}

// Перекрестное произведение (для проверки поворота)
double cross(const QPointF &O, const QPointF &A, const QPointF &B) {
    return (A.x() - O.x()) * (B.y() - O.y()) - (A.y() - O.y()) * (B.x() - O.x());
}

void HullBuilder::processData(QVector<PhaseData> &data) {
    if (data.isEmpty()) return;

    QElapsedTimer timer;
    timer.start(); // Засекаем время для отчета

    // 1. Находим индексы точек, лежащих на выпуклой оболочке
    QVector<int> hullIndices = buildConvexHull(data);

    // Отмечаем стабильные фазы
    for (int i = 0; i < data.size(); ++i) {
        data[i].isStable = hullIndices.contains(i);
    }

    // 2. Расчет E_hull с помощью OpenMP (Параллельно!)
    int n = data.size();

// #pragma omp parallel for — это магия параллелизма
#pragma omp parallel for
    for (int i = 0; i < n; ++i) {
        if (data[i].isStable) {
            data[i].eHull = 0.0;
        } else {
            double minDist = 1e9;
            for (int j = 0; j < hullIndices.size() - 1; ++j) {
                QPointF a(data[hullIndices[j]].composition, data[hullIndices[j]].energy);
                QPointF b(data[hullIndices[j+1]].composition, data[hullIndices[j+1]].energy);
                QPointF p(data[i].composition, data[i].energy);

                double dist = distanceToLine(p, a, b);
                if (dist < minDist) minDist = dist;
            }
            data[i].eHull = minDist;
        }
    }

    // Выводим время в консоль, чтобы ты записала его в отчет
    qDebug() << "Время расчета (мс):" << timer.elapsed()
             << "| Потоков OpenMP:" << omp_get_max_threads();
}

QVector<int> HullBuilder::buildConvexHull(const QVector<PhaseData> &data) {
    int n = data.size();
    if (n < 3) return {};

    QVector<int> indices(n);
    for (int i = 0; i < n; ++i) indices[i] = i;

    std::sort(indices.begin(), indices.end(), [&data](int i1, int i2) {
        return data[i1].composition < data[i2].composition;
    });

    QVector<int> hull;

    // Нижняя часть оболочки
    for (int i = 0; i < n; ++i) {
        while (hull.size() >= 2) {
            int p1 = hull[hull.size() - 2];
            int p2 = hull[hull.size() - 1];
            QPointF O(data[p1].composition, data[p1].energy);
            QPointF A(data[p2].composition, data[p2].energy);
            QPointF B(data[indices[i]].composition, data[indices[i]].energy);

            if (cross(O, A, B) <= 0) hull.pop_back();
            else break;
        }
        hull.push_back(indices[i]);
    }

    // Верхняя часть оболочки
    int lowerSize = hull.size();
    for (int i = n - 2; i >= 0; --i) {
        while (hull.size() > lowerSize) {
            int p1 = hull[hull.size() - 2];
            int p2 = hull[hull.size() - 1];
            QPointF O(data[p1].composition, data[p1].energy);
            QPointF A(data[p2].composition, data[p2].energy);
            QPointF B(data[indices[i]].composition, data[indices[i]].energy);

            if (cross(O, A, B) <= 0) hull.pop_back();
            else break;
        }
        hull.push_back(indices[i]);
    }

    hull.pop_back(); // Удаляем дубликат
    return hull;
}

double HullBuilder::distanceToLine(const QPointF& p, const QPointF& a, const QPointF& b) {
    double dx = b.x() - a.x();
    double dy = b.y() - a.y();
    if (dx == 0) return 0;

    double k = dy / dx;
    double c = a.y() - k * a.x();
    double hullEnergy = k * p.x() + c;

    if (p.y() <= hullEnergy) return 0.0;
    return p.y() - hullEnergy; // Расстояние по вертикали
}