#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

class DatabaseManager {
public:
    static bool initDatabase() {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
        // База в памяти: ":memory:" (или укажи "phases.db", чтобы сохранялось на диск)
        db.setDatabaseName(":memory:");

        if (!db.open()) {
            qDebug() << "Ошибка открытия БД:" << db.lastError().text();
            return false;
        }

        QSqlQuery query;
        // Таблица кандидатов
        bool ok1 = query.exec("CREATE TABLE IF NOT EXISTS Candidates ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                              "composition REAL, "
                              "energy REAL)");

        // Таблица результатов
        bool ok2 = query.exec("CREATE TABLE IF NOT EXISTS Results ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                              "composition REAL, "
                              "e_hull REAL, "
                              "is_stable INTEGER)");

        if (!ok1 || !ok2) {
            qDebug() << "Ошибка создания таблиц:" << query.lastError().text();
            return false;
        }

        qDebug() << "БД успешно инициализирована!";
        return true;
    }
};

#endif // DATABASEMANAGER_H