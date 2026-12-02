#ifndef HULLBUILDER_H
#define HULLBUILDER_H

#include <QVector>
#include <QPointF>

// Структура для точки (состав, энергия)
struct PhaseData {
    double composition; // X
    double energy;      // Y
    double eHull;       // Энергия над оболочкой (заполнится нами)
    bool isStable;      // Лежит ли на оболочке
};

class HullBuilder {
public:
    HullBuilder();

    // Главная функция: принимает данные, находит оболочку, считает E_hull
    void processData(QVector<PhaseData> &data);

private:
    // Построение выпуклой оболочки (Алгоритм Эндрю)
    QVector<int> buildConvexHull(const QVector<PhaseData> &data);

    // Расчет расстояния от точки до линии оболочки
    double distanceToLine(const QPointF& p, const QPointF& a, const QPointF& b);
};

#endif // HULLBUILDER_H